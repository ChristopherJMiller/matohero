//! @ID@ in the SDK's mock host (no game needed): `cargo test`.
#![cfg(unix)]

use bh_mock::{GuiAnswer, Host, sys};

#[test]
fn draws_the_level_name() {
    let host = Host::new();
    host.load_library(&bh_mock::built_library("@LIB@"), "@ID@")
        .unwrap_or_else(|e| panic!("{e}\n{}", host.log_text()));
    host.set_level(Some("water1"));
    host.level_start();
    host.frame();
    host.render_2d();
    assert_eq!(host.texts(), ["Hello: frame 1 in water1"]);
    assert_eq!(
        host.gui_query("@LIB@_text", "somewindow", sys::BH_GUIQ_TEXT, 0),
        Some(GuiAnswer::Text("Hello from @ID@".to_owned()))
    );
    host.shutdown();
    assert!(host.log_text().contains("level water1"), "{}", host.log_text());
    assert!(host.violations().is_empty(), "{:?}", host.violations());
}
