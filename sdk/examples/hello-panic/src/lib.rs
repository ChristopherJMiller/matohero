//! A plugin that panics on frame 100: the host disables it, logs why, and the game goes on.

use bh::prelude::*;

struct Panicky {
    frames: u32,
}

impl Plugin for Panicky {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        reg.on_frame(0, |me, _ctx| {
            me.frames += 1;
            if me.frames == 100 {
                panic!("frame {} is one too many", me.frames);
            }
        })?;
        reg.on_render_2d(0, |me, r2d| {
            r2d.text(16, 48, Rgba::RED, &format!("hello-panic: frame {}", me.frames))
        })?;
        Ok(Panicky { frames: 0 })
    }
}

bh::export_plugin!(Panicky, id = "hello-panic");
