//! gui-demo as a real cdylib in the mock host: its actions count, its query answers the count.
#![cfg(unix)]

use bh_mock::{GuiAnswer, GuiArg, Host, sys};

#[test]
fn gui_demo_in_the_mock_host() {
    let host = Host::new();
    host.load_library(&bh_mock::built_library("gui_demo"), "gui-demo")
        .unwrap_or_else(|e| panic!("{e}\n{}", host.log_text()));
    assert!(host.call_gui_action("gui_demo_opened", "guimodbanner", GuiArg::Int(7)));
    assert!(host.call_gui_action("gui_demo_tick", "guimodbanner", GuiArg::None));
    assert!(host.call_gui_action("GUI_DEMO_TICK", "guimodbanner", GuiArg::None));
    assert_eq!(
        host.gui_query("gui_demo_text", "guimodbanner", sys::BH_GUIQ_TEXT, 0),
        Some(GuiAnswer::Text("Modded: gui-demo's actions ran 3 times".to_owned()))
    );
    // Only the text is answered: the GUI keeps its own position.
    assert_eq!(host.gui_query("gui_demo_text", "guimodbanner", sys::BH_GUIQ_POSX, 0), None);
    assert!(!host.call_gui_action("gui_demo_missing", "guimodbanner", GuiArg::None));
    let log = host.log_text();
    assert!(log.contains("gui_demo_opened called by the window guimodbanner with the number 7"), "{log}");
}
