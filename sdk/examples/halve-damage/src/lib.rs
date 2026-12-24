//! Halves the damage the player takes (docs/plugins.md 4.7): the v1 example of a filter.
//!
//! Damage is a whole number, so the share a hit loses is carried to the next hit: over many hits the
//! player takes `percent` of the damage, exactly. `percent` (default 50) and `on_screen` come from the
//! plugin's config.toml, or the user's plugin-config/halve-damage.toml.

use bh::prelude::*;

struct HalveDamage {
    percent: i32,
    on_screen: bool,
    /// Hundredths of a point owed to the next hit.
    carry: i32,
    hits: u32,
    asked: i64,
    taken: i64,
}

impl Plugin for HalveDamage {
    fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
        let config = reg.config();
        let percent = config.int("percent").unwrap_or(50).clamp(0, 1000) as i32;
        let on_screen = config.bool("on_screen").unwrap_or(true);
        log::info!("the player takes {percent}% of each hit");
        reg.on_damage(0, |me, ctx, dmg| {
            if dmg.is_cancelled() || dmg.amount() <= 0 || dmg.victim().is_none() || dmg.victim() != ctx.player() {
                return;
            }
            let total = dmg.amount() * me.percent + me.carry;
            let amount = total / 100;
            me.carry = total % 100;
            me.hits += 1;
            me.asked += i64::from(dmg.amount());
            me.taken += i64::from(amount);
            log::info!(
                "player hit {}: damage {} -> {amount} (type {:#x}, frame {})",
                me.hits,
                dmg.amount(),
                dmg.damage_type(),
                ctx.frame_count()
            );
            dmg.set_amount(amount);
        })?;
        reg.on_level_start(0, |me, ctx| {
            me.carry = 0;
            log::info!("level {}", ctx.level_name().unwrap_or_default());
        })?;
        reg.on_render_2d(0, |me, r2d| {
            if !me.on_screen || me.hits == 0 {
                return Ok(());
            }
            let line = format!(
                "halve-damage: {} hits on the player, damage {} -> {}",
                me.hits, me.asked, me.taken
            );
            r2d.rect(10, 352, line.len() as i32 * 15 / 2 + 12, 21, Rgba::new(0, 0, 0, 0x80))?;
            r2d.text(16, 356, Rgba::GREEN, &line)
        })?;
        Ok(HalveDamage {
            percent,
            on_screen,
            carry: 0,
            hits: 0,
            asked: 0,
            taken: 0,
        })
    }

    fn shutdown(&mut self) {
        log::info!(
            "shut down: {} hits on the player, damage {} -> {}",
            self.hits,
            self.asked,
            self.taken
        );
    }
}

bh::export_plugin!(HalveDamage, id = "halve-damage");
