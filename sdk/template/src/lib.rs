//! @ID@: a game plugin made from the SDK's template (sdk/README.md). It draws a line at the top left with
//! the level's name and the frame count, logs each level it enters to plugins.log, and answers a GUI query.

use bh::prelude::*;

struct MyPlugin {
    greeting: String,
    frames: u32,
    level: String,
}

impl Plugin for MyPlugin {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        // config.toml, with the player's plugin-config/@ID@.toml on top.
        let greeting = reg.config().str("greeting").unwrap_or_else(|| "Hello".to_owned());
        log::info!("loaded from {}", reg.plugin_dir().display());
        reg.on_level_start(0, |me, ctx| {
            me.level = ctx.level_name().unwrap_or_default();
            log::info!("level {} on frame {}", me.level, me.frames);
        })?;
        reg.on_frame(0, |me, _ctx| {
            me.frames += 1;
        })?;
        reg.on_render_2d(0, |me, r2d| {
            let line = format!("{}: frame {} in {}", me.greeting, me.frames, me.level);
            // A translucent box behind the text (the system font: about 7.5 units a character, 13 high).
            r2d.rect(10, 52, line.len() as i32 * 15 / 2 + 12, 21, Rgba::new(0, 0, 0, 0x80))?;
            r2d.text(16, 56, Rgba::WHITE, &line)
        })?;
        // A query a GUI script can ask for a window's text (`Text ? @LIB@_text 0`; sdk/README.md, "GUI actions
        // and queries"). The game's own scripts don't ask it; a data mod's script can.
        if reg.has_gui() {
            reg.on_gui_query("@LIB@_text", |me, _ctx, q| {
                if q.kind() == GuiQueryKind::Text {
                    q.set_text(&format!("{} from @ID@", me.greeting));
                }
            })?;
        }
        Ok(MyPlugin { greeting, frames: 0, level: String::new() })
    }

    fn shutdown(&mut self) {
        log::info!("shut down after {} frames", self.frames);
    }
}

bh::export_plugin!(MyPlugin, id = "@ID@");
