//! A plugin library that panics on frame 100 is disabled; the host, and the plugin loaded with it, go on.
#![cfg(unix)]

#[test]
fn a_panic_on_frame_100_disables_the_plugin() {
    let host = bh_mock::Host::new();
    let id = host
        .load_library(&bh_mock::built_library("hello_panic"), "hello-panic")
        .unwrap_or_else(|e| panic!("{e}"));
    host.game_ready();
    for _ in 0..99 {
        host.run_frame();
    }
    assert_eq!(host.texts(), ["hello-panic: frame 99"]);
    assert!(host.is_enabled(id));

    host.run_frame(); // frame 100 panics inside the plugin's own std; the guard turns it into BH_ERR_PANIC
    assert_eq!(
        host.state(id),
        bh_mock::PluginState::Disabled("its frame callback returned -1".into())
    );
    assert_eq!(host.subscriptions(id), 0);
    assert!(host.texts().is_empty(), "a disabled plugin draws nothing");
    let log = host.log_text();
    assert!(
        log.contains(
            "[hello-panic] error: panic in frame: frame 100 is one too many (at examples/hello-panic/src/lib.rs:"
        ),
        "{log}"
    );
    assert!(
        log.contains("[host] error: disabled hello-panic: its frame callback returned -1"),
        "{log}"
    );

    for _ in 0..10 {
        host.run_frame(); // the game goes on
    }
    assert_eq!(host.frame_count(), 110);
}
