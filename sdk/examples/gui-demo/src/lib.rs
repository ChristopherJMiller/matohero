//! The code half of the first data mod (`examples/gui-mod`, docs/plugins.md 4.12): GUI actions and a query
//! that a `.gui` script names. On its own it does nothing visible: the game's scripts don't know these
//! names. gui-mod's script does:
//!
//! - `OnActivate gui_demo_opened` on a window of the title screen: the action logs who called it;
//! - `OnProcess gui_demo_tick` on the same window: the action counts the frames the window is up;
//! - `Text ? gui_demo_text 0`: the query answers the window's text, drawn by the game's GUI in its own
//!   font: "Modded: gui-demo's actions ran N times".

use bh::prelude::*;

struct GuiDemo {
    opened: u32,
    ticks: u32,
}

impl Plugin for GuiDemo {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        if !reg.has_gui() {
            log::warn!("this game has no bh.gui (an ABI 0.2 host): nothing to do");
            return Ok(GuiDemo { opened: 0, ticks: 0 });
        }
        reg.on_gui_action("gui_demo_opened", |me, ctx, action| {
            me.opened += 1;
            let param = match action.param() {
                GuiParam::None => "no parameter".to_owned(),
                GuiParam::Int(v) => format!("the number {v}"),
                GuiParam::Text(t) => format!("the text \"{t}\""),
                GuiParam::Window(w) => format!("the window {w}"),
                GuiParam::Icon(i) => format!("the icon {i}"),
            };
            log::info!(
                "{} called by the window {} with {param} (frame {}, opened {} times)",
                action.name(),
                action.caller(),
                ctx.frame_count(),
                me.opened
            );
        })?;
        reg.on_gui_action("gui_demo_tick", |me, _ctx, _action| {
            me.ticks += 1;
        })?;
        reg.on_gui_query("gui_demo_text", |me, _ctx, q| {
            if q.kind() == GuiQueryKind::Text {
                q.set_text(&format!("Modded: gui-demo's actions ran {} times", me.opened + me.ticks));
            }
        })?;
        Ok(GuiDemo { opened: 0, ticks: 0 })
    }

    fn shutdown(&mut self) {
        log::info!("shut down: opened {} times, {} ticks", self.opened, self.ticks);
    }
}

bh::export_plugin!(GuiDemo, id = "gui-demo");
