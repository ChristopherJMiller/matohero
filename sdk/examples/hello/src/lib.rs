//! The hello-world plugin (docs/plugins.md 4.7): counts frames and draws them with the level's name.
//! Where the host has `bh.creature` (the mock does; the game doesn't yet), it also shows the health of
//! the player it saw at start-up, and "gone" once that creature is.

use bh::prelude::*;

struct Hello {
    frames: u32,
    level: String,
    player: Option<CreatureId>,
}

impl Plugin for Hello {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        log::info!("loaded from {}", reg.plugin_dir().display());
        reg.on_game_ready(0, |me, ctx| {
            me.player = ctx.player();
        })?;
        reg.on_frame(0, |me, ctx| {
            me.frames += 1;
            if let Some(name) = ctx.level_name() {
                if name != me.level {
                    log::info!("entered {name} on frame {}", me.frames);
                    me.level = name;
                }
            }
        })?;
        reg.on_render_2d(0, |me, r2d| {
            r2d.text(
                16,
                16,
                Rgba::WHITE,
                &format!("Hello from Rust: frame {} in {}", me.frames, me.level),
            )?;
            if let Some(id) = me.player {
                let line = match r2d.creature(id) {
                    Some(p) => format!("player health {}", p.health()?),
                    None => "player: gone".to_owned(),
                };
                r2d.text(16, 32, Rgba::YELLOW, &line)?;
            }
            Ok(())
        })?;
        Ok(Hello {
            frames: 0,
            level: String::new(),
            player: None,
        })
    }

    fn shutdown(&mut self) {
        log::info!("shut down after {} frames", self.frames);
    }
}

bh::export_plugin!(Hello, id = "hello");
