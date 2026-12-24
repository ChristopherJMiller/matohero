//! Logs the ABI 0.2 events to plugins.log: levels starting and ending, creatures spawning and being
//! removed, and hits that got through, each with its frame. With `on_screen` (config.toml) the last
//! `lines` events are also drawn at the top right; with `input`, the buttons pressed on pad 0 too (the
//! input filter, reading only).

use std::collections::{HashMap, VecDeque};

use bh::prelude::*;

struct EventLogger {
    on_screen: bool,
    lines: usize,
    recent: VecDeque<String>,
    /// The creatures seen spawning this level, with their type names.
    names: HashMap<CreatureId, String>,
    spawned: u32,
    removed: u32,
    hits: u32,
}

impl EventLogger {
    fn note(&mut self, frame: u32, line: String) {
        log::info!("frame {frame}: {line}");
        self.recent.push_back(line);
        while self.recent.len() > self.lines {
            self.recent.pop_front();
        }
    }

    fn who(&self, ctx: &Ctx<'_>, id: CreatureId) -> String {
        if ctx.player() == Some(id) {
            return "the player".to_owned();
        }
        let name = match ctx.creature(id) {
            Some(c) => c.name().unwrap_or_default(),
            None => self.names.get(&id).cloned().unwrap_or_default(),
        };
        format!("{name} #{}.{}", id.slot(), id.generation())
    }
}

/// A line cut to fit the right half of the screen.
fn short(line: &str) -> &str {
    match line.char_indices().nth(SCREEN_CHARS) {
        Some((i, _)) => &line[..i],
        None => line,
    }
}
const SCREEN_CHARS: usize = 44;

impl Plugin for EventLogger {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        let config = reg.config();
        let on_screen = config.bool("on_screen").unwrap_or(true);
        let lines = config.int("lines").unwrap_or(8).clamp(1, 30) as usize;
        if config.bool("input").unwrap_or(false) {
            reg.on_input(0, |me, ctx, input| {
                let Some(pad) = input.pad(0) else { return };
                if pad.pressed() != Buttons::NONE {
                    let line = format!("input: pad 0 pressed {:#x}, holding {:#x}", pad.pressed().0, pad.buttons().0);
                    me.note(ctx.frame_count(), line);
                }
            })?;
        }
        reg.on_level_start(0, |me, ctx| {
            let line = format!("level_start {}", ctx.level_name().unwrap_or_default());
            me.note(ctx.frame_count(), line);
        })?;
        reg.on_level_exit(0, |me, ctx| {
            let line = format!(
                "level_exit {}: {} spawned, {} removed, {} hits",
                ctx.level_name().unwrap_or_default(),
                me.spawned,
                me.removed,
                me.hits
            );
            me.note(ctx.frame_count(), line);
            me.names.clear();
            me.spawned = 0;
            me.removed = 0;
            me.hits = 0;
        })?;
        reg.on_creature_spawned(0, |me, ctx, id| {
            let name = ctx.creature(id).and_then(|c| c.name().ok()).unwrap_or_default();
            me.names.insert(id, name);
            me.spawned += 1;
            let line = format!("creature_spawned {}", me.who(ctx, id));
            me.note(ctx.frame_count(), line);
        })?;
        reg.on_creature_removed(0, |me, ctx, id| {
            me.removed += 1;
            let (health, pos) = match ctx.creature(id) {
                Some(c) => (c.health()?, c.position()?),
                None => (0, Vec3::default()),
            };
            let line = format!(
                "creature_removed {} (health {health}, at {:.0} {:.0} {:.0})",
                me.who(ctx, id),
                pos.x,
                pos.y,
                pos.z
            );
            me.names.remove(&id);
            me.note(ctx.frame_count(), line);
            Ok::<(), bh::Error>(())
        })?;
        reg.on_damage_applied(0, |me, ctx, hit| {
            me.hits += 1;
            let by = match hit.aggressor {
                Some(a) => format!(" by {}", me.who(ctx, a)),
                None => String::new(),
            };
            let line = format!(
                "damage_applied {}{by}: {} (type {:#x}), health {} -> {}{}",
                me.who(ctx, hit.victim),
                hit.amount,
                hit.damage_type,
                hit.health_before,
                hit.health_after,
                if hit.killed { ", killed" } else { "" }
            );
            me.note(ctx.frame_count(), line);
        })?;
        reg.on_render_2d(0, |me, r2d| {
            if !me.on_screen || me.recent.is_empty() {
                return Ok(());
            }
            let width = me.recent.iter().map(|l| short(l).len()).max().unwrap_or(0) as i32 * 15 / 2 + 12;
            let x = (632 - width).max(0);
            r2d.rect(x, 40, width, me.recent.len() as i32 * 16 + 8, Rgba::new(0, 0, 0, 0x80))?;
            for (i, line) in me.recent.iter().enumerate() {
                r2d.text(x + 6, 44 + i as i32 * 16, Rgba::WHITE, short(line))?;
            }
            Ok(())
        })?;
        Ok(EventLogger {
            on_screen,
            lines,
            recent: VecDeque::new(),
            names: HashMap::new(),
            spawned: 0,
            removed: 0,
            hits: 0,
        })
    }
}

bh::export_plugin!(EventLogger, id = "event-logger");
