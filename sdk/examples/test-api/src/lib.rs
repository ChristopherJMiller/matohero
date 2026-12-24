//! The in-game API test (docs/plugins.md 7.4), for `tools/replay.py test-plugins`: it checks what the game's
//! host answers and logs "ok: ..." or "FAIL: ..." lines to plugins.log.
//!
//! - **Stale handles.** A creature is readable during its `creature_removed` and gone (`None`, the host's
//!   `BH_ERR_STALE`) on the next frame; every creature and shootable handle kept at `level_exit` is gone at
//!   the next `level_start`.
//! - **Text.** `render_2d` draws a line each frame; every call must succeed.
//! - **A filter that cancels.** With `cancel` (config.toml) the damage filter cancels every hit on the player,
//!   and no `damage_applied` may follow for the player while it does.
//! - **A deliberate panic.** On the frame after `panic_after` cancelled hits it panics: the host must disable
//!   it (plugins.log) and the game go on (the replay reaches its end; other plugins keep logging).
//! - **Level things.** At each `level_start`: the level's shootables, and `find_shootable` of the first one's
//!   name giving the same handle; the shootable damage filter, reading only, logs the first hits.

use bh::prelude::*;

#[derive(Default)]
struct TestApi {
    cancel: bool,
    panic_after: u32,
    level: String,
    removed: Vec<CreatureId>,
    exited: Vec<CreatureId>,
    exited_shootables: Vec<ShootableId>,
    stale_removed: u32,
    texts: u32,
    text_failed: bool,
    cancels: u32,
    panic_now: bool,
    shootable_hits: u32,
}

impl TestApi {
    fn summary(&self) -> String {
        format!(
            "{} creature handles stale after creature_removed, {} lines drawn, {} hits on the player cancelled, \
             {} shootable hits",
            self.stale_removed, self.texts, self.cancels, self.shootable_hits
        )
    }
}

impl Plugin for TestApi {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        let config = reg.config();
        let me = TestApi {
            cancel: config.bool("cancel").unwrap_or(true),
            panic_after: config.int("panic_after").unwrap_or(2).max(0) as u32,
            ..TestApi::default()
        };
        log::info!("cancel = {}, panic_after = {}", me.cancel, me.panic_after);

        reg.on_creature_removed(0, |me, ctx, id| {
            if ctx.creature(id).is_none() {
                log::error!("FAIL: creature #{}.{} unreadable during its creature_removed", id.slot(), id.generation());
            }
            me.removed.push(id);
        })?;

        reg.on_frame(0, |me, ctx| {
            for id in std::mem::take(&mut me.removed) {
                match ctx.creature(id) {
                    None => me.stale_removed += 1,
                    Some(_) => log::error!(
                        "FAIL: creature #{}.{} still readable a frame after its creature_removed",
                        id.slot(),
                        id.generation()
                    ),
                }
            }
            if me.panic_now {
                panic!("the deliberate panic after {} cancelled hits (frame {})", me.cancels, ctx.frame_count());
            }
        })?;

        reg.on_render_2d(0, |me, r2d| {
            let line = format!("test-api: {} stale, {} cancelled", me.stale_removed, me.cancels);
            match r2d.text(16, 96, Rgba::YELLOW, &line) {
                Ok(()) => me.texts += 1,
                Err(e) if !me.text_failed => {
                    me.text_failed = true;
                    log::error!("FAIL: text returned {e}");
                }
                Err(_) => {}
            }
        })?;

        reg.on_level_exit(0, |me, ctx| {
            me.exited = ctx.creatures().collect();
            me.exited_shootables = ctx.shootables().take(16).collect();
            log::info!("ok: level_exit {}: {}", me.level, me.summary());
        })?;

        reg.on_level_start(0, |me, ctx| {
            me.level = ctx.level_name().unwrap_or_default();
            let (n, mut bad) = (me.exited.len() + me.exited_shootables.len(), 0);
            for id in std::mem::take(&mut me.exited) {
                if ctx.creature(id).is_some() {
                    bad += 1;
                    log::error!("FAIL: creature #{}.{} readable after level_exit", id.slot(), id.generation());
                }
            }
            for id in std::mem::take(&mut me.exited_shootables) {
                if ctx.shootable(id).is_some() {
                    bad += 1;
                    log::error!("FAIL: shootable #{}.{} readable after level_exit", id.slot(), id.generation());
                }
            }
            if n > 0 && bad == 0 {
                log::info!("ok: {n} handles kept at level_exit are stale at level_start {}", me.level);
            }
            if !ctx.has_level() {
                log::error!("FAIL: the host has no bh.level");
                return;
            }
            let all: Vec<ShootableId> = ctx.shootables().collect();
            let Some(&first) = all.first() else {
                log::info!("ok: level {} has no shootables", me.level);
                return;
            };
            let Some(s) = ctx.shootable(first) else {
                log::error!("FAIL: the first shootable of {} is unreadable", me.level);
                return;
            };
            let name = s.name().unwrap_or_default();
            let (pos, state) = (s.position().unwrap_or_default(), s.state());
            match ctx.find_shootable(&name) {
                Some(found) if found == first => log::info!(
                    "ok: level {} has {} shootables; find_shootable(\"{name}\") is the first, at {:.0} {:.0} {:.0}, {:?}",
                    me.level,
                    all.len(),
                    pos.x,
                    pos.y,
                    pos.z,
                    state
                ),
                other => log::error!("FAIL: find_shootable(\"{name}\") gave {other:?}, not {first:?}"),
            }
        })?;

        reg.on_damage(0, |me, ctx, dmg| {
            if me.cancel && dmg.victim().is_some() && dmg.victim() == ctx.player() {
                dmg.set_cancelled(true);
                me.cancels += 1;
                log::info!("cancelled hit {} on the player: damage {} (type {:#x})", me.cancels, dmg.amount(), dmg.damage_type());
                if me.panic_after > 0 && me.cancels >= me.panic_after {
                    me.panic_now = true;
                }
            }
        })?;

        reg.on_damage_applied(0, |me, ctx, hit| {
            if me.cancel && Some(hit.victim) == ctx.player() {
                log::error!("FAIL: a hit on the player got through the cancelling filter ({})", hit.amount);
            }
        })?;

        reg.on_shootable_damage(0, |me, ctx, dmg| {
            me.shootable_hits += 1;
            if me.shootable_hits <= 3 {
                let name = dmg.shootable().and_then(|s| ctx.shootable(s)).and_then(|s| s.name().ok());
                log::info!(
                    "shootable hit {}: {} for {} (type {:#x})",
                    me.shootable_hits,
                    name.as_deref().unwrap_or("(no handle)"),
                    dmg.amount(),
                    dmg.damage_type()
                );
            }
        })?;
        Ok(me)
    }
}

bh::export_plugin!(TestApi, id = "test-api");
