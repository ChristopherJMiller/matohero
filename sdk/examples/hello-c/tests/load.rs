//! hello.c, built by build.rs for the target under test, in the mock host.
#[cfg(unix)]
#[test]
fn hello_c_runs_in_the_mock_host() {
    let host = bh_mock::Host::new();
    host.set_level(Some("FrontEnd"));
    let id = host
        .load_library(env!("BH_HELLO_C").as_ref(), "hello-c")
        .unwrap_or_else(|e| panic!("{e}\n{}", host.log_text()));
    assert_eq!(host.subscriptions(id), 2);
    host.game_ready();
    for _ in 0..3 {
        host.run_frame();
    }
    assert_eq!(host.texts(), ["Hello from C: frame 3 in FrontEnd"]);
    host.set_level(Some("Hub"));
    host.run_frame();
    assert_eq!(host.texts(), ["Hello from C: frame 4 in Hub"]);
    host.shutdown();
    let log = host.log_text();
    assert!(log.contains("[hello-c] info: hello from C: loaded"), "{log}");
    assert!(log.contains("[hello-c] info: hello from C: shut down"), "{log}");
    assert!(host.violations().is_empty(), "{:?}", host.violations());
}
