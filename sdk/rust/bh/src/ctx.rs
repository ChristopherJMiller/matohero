//! The context a callback gets, and the views it hands out.

use core::marker::PhantomData;
use core::ops::{Deref, DerefMut};

use crate::__rt::{Tables, field};
use crate::{CreatureId, Error, Result, Rgba, Vec3, sys};

/// Access to the game during one callback, on the main thread.
///
/// It exists only for the length of the call, and it is neither `Send` nor `Sync`:
///
/// ```compile_fail
/// fn send<T: Send>() {}
/// send::<bh::Ctx<'static>>();
/// ```
///
/// ```compile_fail
/// fn sync<T: Sync>() {}
/// sync::<bh::Ctx<'static>>();
/// ```
pub struct Ctx<'f> {
    raw: *mut sys::bh_ctx,
    t: &'f Tables,
    _not_send: PhantomData<*mut ()>,
}

impl<'f> Ctx<'f> {
    pub(crate) fn new(raw: *mut sys::bh_ctx, t: &'f Tables) -> Ctx<'f> {
        Ctx {
            raw,
            t,
            _not_send: PhantomData,
        }
    }

    /// The raw `bh_ctx`, for calling a table this SDK doesn't wrap yet.
    pub fn as_raw(&self) -> *mut sys::bh_ctx {
        self.raw
    }

    /// Frames since start-up.
    pub fn frame_count(&self) -> u32 {
        match field!(self.t.game, sys::bh_game_v0, frame_count) {
            // SAFETY: raw is this callback's ctx, and init checked that bh.game v0 is whole.
            Some(f) => unsafe { f(self.raw) },
            None => 0,
        }
    }

    /// The last frame's length in seconds (`FRAMETIME`).
    pub fn frame_time(&self) -> f32 {
        match field!(self.t.game, sys::bh_game_v0, frame_time) {
            // SAFETY: as for frame_count.
            Some(f) => unsafe { f(self.raw) },
            None => 0.0,
        }
    }

    /// Whether the game is paused.
    pub fn paused(&self) -> bool {
        match field!(self.t.game, sys::bh_game_v0, paused) {
            // SAFETY: as for frame_count.
            Some(f) => unsafe { f(self.raw) != 0 },
            None => false,
        }
    }

    /// The current level's name, or `None` if no level is loaded.
    pub fn level_name(&self) -> Option<String> {
        let f = field!(self.t.game, sys::bh_game_v0, level_name)?;
        let mut buf = vec![0u8; 64];
        loop {
            // SAFETY: buf has buf.len() writable bytes; the host writes at most cap.
            let n = unsafe { f(self.raw, buf.as_mut_ptr().cast(), buf.len() as u32) } as usize;
            if n == 0 {
                return None;
            }
            if n <= buf.len() {
                buf.truncate(n);
                return Some(String::from_utf8_lossy(&buf).into_owned());
            }
            buf.resize(n, 0);
        }
    }

    /// Whether the host has the `bh.creature` table (ABI 0.2 hosts do).
    pub fn has_creatures(&self) -> bool {
        !self.t.creature.is_null()
    }

    /// The plugin's configuration.
    pub fn config(&self) -> crate::Config<'_> {
        crate::Config::new(self.t)
    }

    /// The player's creature, if there is one (and the host has `bh.creature`).
    pub fn player(&self) -> Option<CreatureId> {
        let f = field!(self.t.creature, sys::bh_creature_v0, player)?;
        // SAFETY: raw is this callback's ctx.
        CreatureId::from_raw(unsafe { f(self.raw) })
    }

    /// The live creatures.
    pub fn creatures(&self) -> Creatures<'_> {
        Creatures {
            raw: self.raw,
            next: field!(self.t.creature, sys::bh_creature_v0, next),
            prev: 0,
            _ctx: PhantomData,
        }
    }

    /// A view of a creature, or `None` if it is gone. The view can't outlive the callback; keep the id.
    pub fn creature(&self, id: CreatureId) -> Option<CreatureRef<'_>> {
        let health = field!(self.t.creature, sys::bh_creature_v0, health)?;
        let mut out = 0;
        // SAFETY: raw is this callback's ctx; out is a valid out-pointer.
        match unsafe { health(self.raw, id.raw(), &mut out) } {
            0 => Some(CreatureRef {
                raw: self.raw,
                t: self.t,
                id,
                _ctx: PhantomData,
            }),
            _ => None,
        }
    }

    /// A creature to change, or `None` if it is gone. Changes are deferred to the safe point.
    pub fn creature_mut(&mut self, id: CreatureId) -> Option<CreatureMut<'_>> {
        self.creature(id)?;
        Some(CreatureMut {
            raw: self.raw,
            t: self.t,
            id,
            _ctx: PhantomData,
        })
    }
}

/// The context of a `render_2d` callback: a [`Ctx`] that can also draw.
pub struct Render2d<'f> {
    ctx: Ctx<'f>,
}

impl<'f> Render2d<'f> {
    pub(crate) fn new(raw: *mut sys::bh_ctx, t: &'f Tables) -> Render2d<'f> {
        Render2d { ctx: Ctx::new(raw, t) }
    }

    /// Draws `text` with the game's debug font at (`x`, `y`) on a 640x480 virtual screen.
    pub fn text(&mut self, x: i32, y: i32, colour: Rgba, text: &str) -> Result<()> {
        let f = field!(self.ctx.t.render2d, sys::bh_render2d_v0, text).ok_or(Error::Unsupported)?;
        // SAFETY: raw is this callback's ctx; the host copies the string before returning.
        Error::check(unsafe { f(self.ctx.raw, x, y, colour.0, crate::to_bh_str(text)) })
    }

    /// Fills a rectangle on the 640x480 virtual screen.
    pub fn rect(&mut self, x: i32, y: i32, w: i32, h: i32, colour: Rgba) -> Result<()> {
        let f = field!(self.ctx.t.render2d, sys::bh_render2d_v0, rect).ok_or(Error::Unsupported)?;
        // SAFETY: raw is this callback's ctx.
        Error::check(unsafe { f(self.ctx.raw, x, y, w, h, colour.0) })
    }
}

impl<'f> Deref for Render2d<'f> {
    type Target = Ctx<'f>;
    fn deref(&self) -> &Ctx<'f> {
        &self.ctx
    }
}

impl<'f> DerefMut for Render2d<'f> {
    fn deref_mut(&mut self) -> &mut Ctx<'f> {
        &mut self.ctx
    }
}

/// The live creatures, from [`Ctx::creatures`].
pub struct Creatures<'c> {
    raw: *mut sys::bh_ctx,
    next: Option<unsafe extern "C" fn(*mut sys::bh_ctx, sys::bh_creature) -> sys::bh_creature>,
    prev: sys::bh_creature,
    _ctx: PhantomData<&'c ()>,
}

impl Iterator for Creatures<'_> {
    type Item = CreatureId;
    fn next(&mut self) -> Option<CreatureId> {
        let f = self.next?;
        // SAFETY: raw is the callback's ctx, which this iterator borrows.
        let id = CreatureId::from_raw(unsafe { f(self.raw, self.prev) })?;
        self.prev = id.raw();
        Some(id)
    }
}

/// A creature that was live when the view was made, borrowed from the callback's [`Ctx`].
pub struct CreatureRef<'c> {
    raw: *mut sys::bh_ctx,
    t: &'c Tables,
    id: CreatureId,
    _ctx: PhantomData<*mut ()>,
}

impl CreatureRef<'_> {
    /// Its handle, to keep across frames.
    pub fn id(&self) -> CreatureId {
        self.id
    }

    /// Its position.
    pub fn position(&self) -> Result<Vec3> {
        let f = field!(self.t.creature, sys::bh_creature_v0, position).ok_or(Error::Unsupported)?;
        let mut out = sys::bh_vec3 { x: 0.0, y: 0.0, z: 0.0 };
        // SAFETY: raw is the callback's ctx; out is a valid out-pointer.
        Error::check(unsafe { f(self.raw, self.id.raw(), &mut out) })?;
        Ok(out.into())
    }

    /// Its health. A [`CreatureMut::set_health`] shows only after the next safe point.
    pub fn health(&self) -> Result<i32> {
        let f = field!(self.t.creature, sys::bh_creature_v0, health).ok_or(Error::Unsupported)?;
        let mut out = 0;
        // SAFETY: as for position.
        Error::check(unsafe { f(self.raw, self.id.raw(), &mut out) })?;
        Ok(out)
    }

    /// Its maximum health.
    pub fn max_health(&self) -> Result<i32> {
        let f = field!(self.t.creature, sys::bh_creature_v0, max_health).ok_or(Error::Unsupported)?;
        let mut out = 0;
        // SAFETY: as for position.
        Error::check(unsafe { f(self.raw, self.id.raw(), &mut out) })?;
        Ok(out)
    }

    /// Its creature type's name.
    pub fn name(&self) -> Result<String> {
        let f = field!(self.t.creature, sys::bh_creature_v0, name).ok_or(Error::Unsupported)?;
        let mut buf = vec![0u8; 64];
        loop {
            // SAFETY: buf has buf.len() writable bytes; the host writes at most cap.
            let n = unsafe { f(self.raw, self.id.raw(), buf.as_mut_ptr().cast(), buf.len() as u32) } as usize;
            if n <= buf.len() {
                buf.truncate(n);
                return Ok(String::from_utf8_lossy(&buf).into_owned());
            }
            buf.resize(n, 0);
        }
    }

    /// Whether it is the player.
    pub fn is_player(&self) -> bool {
        field!(self.t.creature, sys::bh_creature_v0, player)
            // SAFETY: raw is the callback's ctx.
            .is_some_and(|f| unsafe { f(self.raw) } == self.id.raw())
    }
}

/// A creature to change, from [`Ctx::creature_mut`]. It holds the context mutably, so there is one at a
/// time.
pub struct CreatureMut<'c> {
    raw: *mut sys::bh_ctx,
    t: &'c Tables,
    id: CreatureId,
    _ctx: PhantomData<&'c mut *mut ()>,
}

impl CreatureMut<'_> {
    /// Its handle.
    pub fn id(&self) -> CreatureId {
        self.id
    }

    /// Sets its health at the next safe point (after the frame event); reads return the old value until
    /// then. `Err(Unsupported)` on a host without this function.
    pub fn set_health(&mut self, health: i32) -> Result<()> {
        let f = field!(self.t.creature, sys::bh_creature_v0, set_health).ok_or(Error::Unsupported)?;
        // SAFETY: raw is the callback's ctx.
        Error::check(unsafe { f(self.raw, self.id.raw(), health) })
    }
}
