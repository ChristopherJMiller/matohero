//! The safe Rust SDK for BIONICLE Heroes plugins (docs/plugins.md, section 4).
//!
//! A plugin is a `cdylib` with one type that implements [`Plugin`], exported with [`export_plugin!`]:
//!
//! ```no_run
//! use bh::prelude::*;
//!
//! struct Hello {
//!     frames: u32,
//! }
//!
//! impl Plugin for Hello {
//!     fn init(reg: &mut Registrar<Self>) -> bh::Result<Self> {
//!         log::info!("loaded from {}", reg.plugin_dir().display());
//!         reg.on_frame(0, |me, _ctx| me.frames += 1)?;
//!         reg.on_render_2d(0, |me, r2d| r2d.text(16, 16, Rgba::WHITE, &format!("frame {}", me.frames)))?;
//!         Ok(Hello { frames: 0 })
//!     }
//! }
//!
//! bh::export_plugin!(Hello, id = "hello");
//! ```
//!
//! What the crate guarantees, so a plugin needs no `unsafe`:
//! - **Game access needs a context.** Callbacks get a [`Ctx`] (or a [`Render2d`]) that is valid only for
//!   that call and is neither `Send` nor `Sync`, so the game can't be touched from another thread or
//!   outside a callback.
//! - **Handles are checked.** A [`CreatureId`] or [`ShootableId`] carries a generation: once its object
//!   is gone, [`Ctx::creature`] or [`Ctx::shootable`] returns `None`, never a different object that
//!   reused the slot.
//! - **Filters change a payload, events only report one.** [`Registrar::on_damage`],
//!   [`Registrar::on_shootable_damage`] and [`Registrar::on_input`] get `&mut` views of the hit and the
//!   pads; every other callback reads, except a GUI query's, which answers through [`GuiQuery`]'s setters.
//! - **Writes are deferred.** [`CreatureMut::set_health`] is applied by the host at the safe point after
//!   the frame event, outside every game loop, and it needs `&mut Ctx`.
//! - **Panics stop at the boundary.** Every entry point catches panics: the panic is logged with its
//!   message and location, the host is told (`BH_ERR_PANIC`) and disables the plugin, and the game goes
//!   on. Plugins must keep `panic = "unwind"` (the default); with `panic = "abort"` this crate refuses
//!   to build.
//! - **Versions are checked.** `init` refuses a host whose ABI major differs or whose minor is older
//!   than this SDK's, and every call checks the table's `size` first, so a function an older host lacks
//!   is [`Error::Unsupported`], not a jump through garbage.
//!
//! A callback may return `()` or `bh::Result<()>`. An `Err` is logged as a warning and the plugin stays
//! enabled; only a panic disables it.
//!
//! ABI 0.3 adds the level's named things and the GUI. [`Ctx::find_creature`], [`Ctx::find_shootable`],
//! [`Ctx::shootables`] and [`Ctx::puzzle`] read the current level (`bh.level`); [`Registrar::on_gui_action`]
//! and [`Registrar::on_gui_query`] add actions and queries that the game's `.gui` scripts call by name
//! (`bh.gui`), registered during `init`. Both tables are optional: on a host without them the finds
//! return `None` and the registrations [`Error::Unsupported`] ([`Ctx::has_level`],
//! [`Registrar::has_gui`]). Plugins built with this SDK need a host with ABI 0.3.
#![deny(unsafe_op_in_unsafe_fn)]
#![warn(missing_docs)]

#[cfg(panic = "abort")]
compile_error!("bh plugins must build with panic = \"unwind\": with \"abort\" a panic takes the game down");

#[doc(hidden)]
pub mod __rt;
mod ctx;
mod macros;
mod payload;

pub use __rt::{CallbackReturn, Plugin, Registrar};
pub use bh_sys as sys;
pub use ctx::{
    CreatureMut, CreatureRef, Creatures, Ctx, PuzzleState, Render2d, ShootableRef, ShootableState, Shootables,
};
pub use payload::{
    Buttons, Config, ConfigValue, Damage, DamageApplied, GuiAction, GuiParam, GuiQuery, GuiQueryKind, Input, Pad,
    ShootableDamage,
};

/// What plugins usually need: `use bh::prelude::*;`.
pub mod prelude {
    pub use crate::{
        Buttons, CreatureId, Ctx, Damage, DamageApplied, GuiAction, GuiParam, GuiQuery, GuiQueryKind, Input, Plugin,
        Registrar, Render2d, Rgba, ShootableDamage, ShootableId, Vec3,
    };
}

/// An error from the host or the SDK. Each is a status code of the ABI (`BH_ERR_*`).
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum Error {
    /// The plugin's code panicked (`BH_ERR_PANIC`).
    Panic,
    /// The handle names an object that is gone (`BH_ERR_STALE`).
    Stale,
    /// An argument was invalid (`BH_ERR_BAD_ARG`).
    BadArg,
    /// The host lacks this ABI version, event, table or function (`BH_ERR_UNSUPPORTED`).
    Unsupported,
    /// Not valid in this callback (`BH_ERR_CONTEXT`).
    Context,
    /// No such key (`BH_ERR_NOT_FOUND`).
    NotFound,
    /// A status code this SDK doesn't know.
    Other(i32),
}

/// `Result<T, bh::Error>`.
pub type Result<T, E = Error> = core::result::Result<T, E>;

impl Error {
    /// The error for a status code; `Ok(())` for `BH_OK` (0).
    pub fn check(code: i32) -> Result<()> {
        match code {
            0 => Ok(()),
            sys::BH_ERR_PANIC => Err(Error::Panic),
            sys::BH_ERR_STALE => Err(Error::Stale),
            sys::BH_ERR_BAD_ARG => Err(Error::BadArg),
            sys::BH_ERR_UNSUPPORTED => Err(Error::Unsupported),
            sys::BH_ERR_CONTEXT => Err(Error::Context),
            sys::BH_ERR_NOT_FOUND => Err(Error::NotFound),
            other => Err(Error::Other(other)),
        }
    }

    /// This error's status code.
    pub fn code(self) -> i32 {
        match self {
            Error::Panic => sys::BH_ERR_PANIC,
            Error::Stale => sys::BH_ERR_STALE,
            Error::BadArg => sys::BH_ERR_BAD_ARG,
            Error::Unsupported => sys::BH_ERR_UNSUPPORTED,
            Error::Context => sys::BH_ERR_CONTEXT,
            Error::NotFound => sys::BH_ERR_NOT_FOUND,
            Error::Other(code) => code,
        }
    }
}

impl core::fmt::Display for Error {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        match self {
            Error::Panic => f.write_str("the plugin panicked"),
            Error::Stale => f.write_str("the object is gone (stale handle)"),
            Error::BadArg => f.write_str("invalid argument"),
            Error::Unsupported => f.write_str("not supported by this host"),
            Error::Context => f.write_str("not valid in this callback"),
            Error::NotFound => f.write_str("not found"),
            Error::Other(code) => write!(f, "status {code}"),
        }
    }
}

impl std::error::Error for Error {}

/// A colour as 0xRRGGBBAA.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct Rgba(pub u32);

impl Rgba {
    /// Opaque white.
    pub const WHITE: Rgba = Rgba(0xffff_ffff);
    /// Opaque black.
    pub const BLACK: Rgba = Rgba(0x0000_00ff);
    /// Opaque red.
    pub const RED: Rgba = Rgba(0xff00_00ff);
    /// Opaque green.
    pub const GREEN: Rgba = Rgba(0x00ff_00ff);
    /// Opaque yellow.
    pub const YELLOW: Rgba = Rgba(0xffff_00ff);

    /// A colour from its four channels.
    pub const fn new(r: u8, g: u8, b: u8, a: u8) -> Rgba {
        Rgba((r as u32) << 24 | (g as u32) << 16 | (b as u32) << 8 | a as u32)
    }
}

/// A position or direction in the game's units (the layout of `NUVEC` and `bh_vec3`).
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Vec3 {
    /// x
    pub x: f32,
    /// y
    pub y: f32,
    /// z
    pub z: f32,
}

impl From<sys::bh_vec3> for Vec3 {
    fn from(v: sys::bh_vec3) -> Vec3 {
        Vec3 { x: v.x, y: v.y, z: v.z }
    }
}

/// A creature handle: a slot and a generation (`bh_creature`). Keep it across frames, look it up again
/// with [`Ctx::creature`] each time: a stale one gives `None`.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub struct CreatureId(core::num::NonZeroU32);

impl CreatureId {
    /// The handle for a raw `bh_creature`, or `None` for 0.
    pub fn from_raw(raw: sys::bh_creature) -> Option<CreatureId> {
        core::num::NonZeroU32::new(raw).map(CreatureId)
    }

    /// The raw `bh_creature`.
    pub fn raw(self) -> sys::bh_creature {
        self.0.get()
    }

    /// The pool slot (bits 0-11).
    pub fn slot(self) -> u32 {
        self.raw() & ((1 << sys::BH_HANDLE_SLOT_BITS) - 1)
    }

    /// The slot's generation when the handle was made (bits 12-31).
    pub fn generation(self) -> u32 {
        self.raw() >> sys::BH_HANDLE_SLOT_BITS
    }
}

/// A shootable handle: one of the level's breakable or switchable objects (crates, walls, switches, the
/// hub's portals), a table slot and a generation (`bh_shootable`). Every one goes stale at level exit:
/// look it up again with [`Ctx::shootable`] each time, and a stale one gives `None`.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub struct ShootableId(core::num::NonZeroU32);

impl ShootableId {
    /// The handle for a raw `bh_shootable`, or `None` for 0.
    pub fn from_raw(raw: sys::bh_shootable) -> Option<ShootableId> {
        core::num::NonZeroU32::new(raw).map(ShootableId)
    }

    /// The raw `bh_shootable`.
    pub fn raw(self) -> sys::bh_shootable {
        self.0.get()
    }

    /// The table slot (bits 0-11).
    pub fn slot(self) -> u32 {
        self.raw() & ((1 << sys::BH_HANDLE_SLOT_BITS) - 1)
    }

    /// The slot's generation when the handle was made (bits 12-31).
    pub fn generation(self) -> u32 {
        self.raw() >> sys::BH_HANDLE_SLOT_BITS
    }
}

/// Converts a host string to `&str`, replacing invalid UTF-8 (a host bug) rather than trusting it.
fn host_str<'a>(s: sys::bh_str) -> std::borrow::Cow<'a, str> {
    if s.ptr.is_null() || s.len == 0 {
        return std::borrow::Cow::Borrowed("");
    }
    // SAFETY: the ABI says a returned bh_str points at len readable bytes for at least as long as 'a
    // (the callback, or until shutdown for plugin_dir); callers pick 'a accordingly.
    let bytes = unsafe { core::slice::from_raw_parts(s.ptr.cast::<u8>(), s.len as usize) };
    String::from_utf8_lossy(bytes)
}

/// A `bh_str` borrowing `s`. Strings longer than 4 GiB are cut (the ABI's length is 32 bits).
fn to_bh_str(s: &str) -> sys::bh_str {
    sys::bh_str {
        ptr: s.as_ptr().cast(),
        len: u32::try_from(s.len()).unwrap_or(u32::MAX),
    }
}
