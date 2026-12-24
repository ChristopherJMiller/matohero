//! The FFI layer: the descriptor, `init`/`shutdown`, the callback trampolines, the panic guard and the
//! `log` backend. `export_plugin!` expands to calls into this module; nothing else should use it.

use core::cell::{Cell, RefCell};
use core::ffi::c_void;
use core::marker::PhantomData;
use core::ptr;
use core::sync::atomic::{AtomicPtr, Ordering};
use std::borrow::Cow;
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::path::PathBuf;
use std::sync::Once;

use crate::payload::{Config, Damage, DamageApplied, GuiAction, GuiQuery, Input, ShootableDamage};
use crate::{CreatureId, Ctx, Error, Render2d, Result, sys};

/// Reads a table field the host may not have filled in: `None` if the table is NULL, its `size` doesn't
/// cover the field, or the field is NULL. Reads through raw pointers only, so a short table from an
/// older host is never covered by a reference.
macro_rules! field {
    ($table:expr, $ty:ty, $field:ident) => {{
        let t: *const $ty = $table;
        if t.is_null() {
            None
        } else {
            // SAFETY: the host keeps a table alive and unchanged until shutdown, and fills in at least
            // its size field; the field itself is read only if size covers it.
            unsafe {
                let size = ::core::ptr::read(::core::ptr::addr_of!((*t).size)) as usize;
                let end = ::core::mem::offset_of!($ty, $field)
                    + $crate::__rt::size_of_field(::core::ptr::addr_of!((*t).$field));
                if size >= end {
                    ::core::ptr::read(::core::ptr::addr_of!((*t).$field))
                } else {
                    None
                }
            }
        }
    }};
}
pub(crate) use field;

#[doc(hidden)]
pub const fn size_of_field<T>(_: *const T) -> usize {
    core::mem::size_of::<T>()
}

/// The tables a plugin got at init. All pointers stay valid until shutdown.
#[derive(Clone, Copy)]
pub(crate) struct Tables {
    pub host: *mut sys::bh_host,
    pub core: *const sys::bh_core,
    pub game: *const sys::bh_game_v0,
    pub render2d: *const sys::bh_render2d_v0,
    pub creature: *const sys::bh_creature_v0,
    /// ABI 0.3; NULL on a host without it, like the two below.
    pub level: *const sys::bh_level_v0,
    pub gui: *const sys::bh_gui_v0,
}

impl Tables {
    pub(crate) fn log(&self, level: u32, msg: &str) {
        if let Some(log) = field!(self.core, sys::bh_core, log) {
            // SAFETY: host and core are what init got; log may be called from any thread.
            unsafe { log(self.host, level, crate::to_bh_str(msg)) }
        }
    }
}

/// A plugin: one type per library, exported with [`export_plugin!`](crate::export_plugin).
pub trait Plugin: Sized + 'static {
    /// Called once when the plugin loads. Subscribe to events with `reg` and return the plugin's state,
    /// or an error to refuse loading (nothing registered is called, and `shutdown` isn't).
    fn init(reg: &mut Registrar<Self>) -> Result<Self>;

    /// Called once at exit, if the plugin is still enabled. The state is dropped afterwards; the library
    /// is never unloaded.
    fn shutdown(&mut self) {}
}

/// What a callback may return: `()`, or `bh::Result<()>` to use `?`. An `Err` is logged as a warning;
/// the plugin stays enabled.
pub trait CallbackReturn {
    /// The callback's outcome.
    fn into_result(self) -> Result<()>;
}

impl CallbackReturn for () {
    fn into_result(self) -> Result<()> {
        Ok(())
    }
}

impl CallbackReturn for Result<()> {
    fn into_result(self) -> Result<()> {
        self
    }
}

type Handler<P> = Box<dyn FnMut(&mut P, &Tables, *mut sys::bh_ctx, *const c_void) -> Result<()>>;

struct Inner<P> {
    plugin: Option<P>,
    handlers: Vec<Handler<P>>,
}

struct Runtime<P> {
    id: &'static str,
    t: Tables,
    /// The borrow flag that turns an (impossible) re-entrant callback into a panic, not aliased `&mut`.
    cell: RefCell<Inner<P>>,
    /// Set by a panic: the plugin's state may be broken, so no plugin code runs again.
    poisoned: Cell<bool>,
    /// The `user` pointers given to subscribe; boxed so their addresses never move.
    subs: RefCell<Vec<Box<SubRec<P>>>>,
}

struct SubRec<P> {
    rt: *const Runtime<P>,
    index: usize,
    /// What the callback is, for log lines: the event's name, or "gui action NAME".
    event: Cow<'static, str>,
}

/// Registers a plugin's callbacks during [`Plugin::init`].
pub struct Registrar<P: Plugin> {
    rt: *const Runtime<P>,
    _not_send: PhantomData<*mut ()>,
}

impl<P: Plugin> Registrar<P> {
    fn rt(&self) -> &Runtime<P> {
        // SAFETY: a Registrar lives only inside init, while the runtime is alive.
        unsafe { &*self.rt }
    }

    /// The plugin's id, as exported.
    pub fn id(&self) -> &'static str {
        self.rt().id
    }

    /// The plugin's folder (`plugins/<id>/`).
    pub fn plugin_dir(&self) -> PathBuf {
        let t = &self.rt().t;
        let Some(f) = field!(t.core, sys::bh_core, plugin_dir) else {
            return PathBuf::new();
        };
        let mut out = sys::bh_str {
            ptr: ptr::null(),
            len: 0,
        };
        // SAFETY: host and core are init's; out is a valid out-pointer.
        if unsafe { f(t.host, &mut out) } != 0 {
            return PathBuf::new();
        }
        PathBuf::from(crate::host_str(out).into_owned())
    }

    /// Whether the host has the `bh.creature` table (ABI 0.2 hosts do).
    pub fn has_creatures(&self) -> bool {
        !self.rt().t.creature.is_null()
    }

    /// Whether the host has the `bh.level` table (ABI 0.3 hosts do).
    pub fn has_level(&self) -> bool {
        !self.rt().t.level.is_null()
    }

    /// Whether the host has the `bh.gui` table (ABI 0.3 hosts do), which
    /// [`on_gui_action`](Self::on_gui_action) and [`on_gui_query`](Self::on_gui_query) need.
    pub fn has_gui(&self) -> bool {
        !self.rt().t.gui.is_null()
    }

    /// The plugin's configuration: its `config.toml`, with the user's file on top.
    pub fn config(&self) -> Config<'_> {
        Config::new(&self.rt().t)
    }

    /// Runs `f` once, after the GUI and the title screen load. Lower `order` runs first.
    pub fn on_game_ready<R: CallbackReturn>(
        &mut self,
        order: i32,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>) -> R + 'static,
    ) -> Result<()> {
        self.subscribe(
            sys::BH_EV_GAME_READY,
            "game_ready",
            order,
            Box::new(move |p, t, raw, _| f(p, &mut Ctx::new(raw, t)).into_result()),
        )
    }

    /// Runs `f` every frame, after the game's logic. Writes made here are applied right after the
    /// frame event, at the safe point.
    pub fn on_frame<R: CallbackReturn>(
        &mut self,
        order: i32,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>) -> R + 'static,
    ) -> Result<()> {
        self.subscribe(
            sys::BH_EV_FRAME,
            "frame",
            order,
            Box::new(move |p, t, raw, _| f(p, &mut Ctx::new(raw, t)).into_result()),
        )
    }

    /// Runs `f` every frame inside the 2D scene, after the GUI: the only place to draw.
    pub fn on_render_2d<R: CallbackReturn>(
        &mut self,
        order: i32,
        mut f: impl FnMut(&mut P, &mut Render2d<'_>) -> R + 'static,
    ) -> Result<()> {
        self.subscribe(
            sys::BH_EV_RENDER_2D,
            "render_2d",
            order,
            Box::new(move |p, t, raw, _| f(p, &mut Render2d::new(raw, t)).into_result()),
        )
    }

    /// Runs `f` when a level (the front end too) has loaded, before its first frame.
    pub fn on_level_start<R: CallbackReturn>(
        &mut self,
        order: i32,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>) -> R + 'static,
    ) -> Result<()> {
        self.subscribe(
            sys::BH_EV_LEVEL_START,
            "level_start",
            order,
            Box::new(move |p, t, raw, _| f(p, &mut Ctx::new(raw, t)).into_result()),
        )
    }

    /// Runs `f` after a level's last frame, before it unloads. Every [`CreatureId`] is stale after it:
    /// drop what is kept per creature.
    pub fn on_level_exit<R: CallbackReturn>(
        &mut self,
        order: i32,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>) -> R + 'static,
    ) -> Result<()> {
        self.subscribe(
            sys::BH_EV_LEVEL_EXIT,
            "level_exit",
            order,
            Box::new(move |p, t, raw, _| f(p, &mut Ctx::new(raw, t)).into_result()),
        )
    }

    /// Runs `f` when a creature joins the level. Its position and script are set just after: read
    /// them on the next frame.
    pub fn on_creature_spawned<R: CallbackReturn>(
        &mut self,
        order: i32,
        f: impl FnMut(&mut P, &mut Ctx<'_>, CreatureId) -> R + 'static,
    ) -> Result<()> {
        self.creature_event(sys::BH_EV_CREATURE_SPAWNED, "creature_spawned", order, f)
    }

    /// Runs `f` when a creature leaves the level: it is still readable during the call and gone after
    /// it. Creatures still there at level exit get no call (see [`on_level_exit`](Self::on_level_exit)).
    pub fn on_creature_removed<R: CallbackReturn>(
        &mut self,
        order: i32,
        f: impl FnMut(&mut P, &mut Ctx<'_>, CreatureId) -> R + 'static,
    ) -> Result<()> {
        self.creature_event(sys::BH_EV_CREATURE_REMOVED, "creature_removed", order, f)
    }

    fn creature_event<R: CallbackReturn>(
        &mut self,
        event: u32,
        name: &'static str,
        order: i32,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>, CreatureId) -> R + 'static,
    ) -> Result<()> {
        self.subscribe(
            event,
            name,
            order,
            Box::new(move |p, t, raw, payload| {
                // SAFETY: the host passes this event a bh_creature_event, alive for the call.
                let Some(ev) = (unsafe { payload_ref::<sys::bh_creature_event>(payload) }) else {
                    return Err(Error::BadArg);
                };
                let Some(id) = CreatureId::from_raw(ev.creature) else {
                    return Ok(());
                };
                f(p, &mut Ctx::new(raw, t), id).into_result()
            }),
        )
    }

    /// Runs `f` for each hit that got through (a creature's or the player's health went down).
    pub fn on_damage_applied<R: CallbackReturn>(
        &mut self,
        order: i32,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>, &DamageApplied) -> R + 'static,
    ) -> Result<()> {
        self.subscribe(
            sys::BH_EV_DAMAGE_APPLIED,
            "damage_applied",
            order,
            Box::new(move |p, t, raw, payload| {
                // SAFETY: the host passes this event a bh_damage_applied, alive for the call.
                let Some(d) = (unsafe { payload_ref::<sys::bh_damage_applied>(payload) }) else {
                    return Err(Error::BadArg);
                };
                let Some(d) = DamageApplied::from_raw(d) else {
                    return Ok(());
                };
                f(p, &mut Ctx::new(raw, t), &d).into_result()
            }),
        )
    }

    /// Filters each hit before the game applies it: `f` may change the amount and type, or cancel it.
    /// Subscribers run in order, each seeing the one before's changes.
    pub fn on_damage<R: CallbackReturn>(
        &mut self,
        order: i32,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>, &mut Damage<'_>) -> R + 'static,
    ) -> Result<()> {
        self.subscribe(
            sys::BH_FL_DAMAGE,
            "damage filter",
            order,
            Box::new(move |p, t, raw, payload| {
                // SAFETY: the host passes this filter a bh_damage it owns for the call and lets the
                // subscriber change; nothing else touches it meanwhile.
                let Some(d) = (unsafe { payload_mut::<sys::bh_damage>(payload) }) else {
                    return Err(Error::BadArg);
                };
                f(p, &mut Ctx::new(raw, t), &mut Damage::new(d)).into_result()
            }),
        )
    }

    /// Filters each hit on a shootable (a crate, a wall, a switch...) before the game applies it: `f` may
    /// change the amount and type, or cancel it (the game then ignores the hit). Subscribers run in order,
    /// each seeing the one before's changes.
    pub fn on_shootable_damage<R: CallbackReturn>(
        &mut self,
        order: i32,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>, &mut ShootableDamage<'_>) -> R + 'static,
    ) -> Result<()> {
        self.subscribe(
            sys::BH_FL_SHOOTABLE_DAMAGE,
            "shootable damage filter",
            order,
            Box::new(move |p, t, raw, payload| {
                // SAFETY: as for on_damage, with a bh_shootable_damage.
                let Some(d) = (unsafe { payload_mut::<sys::bh_shootable_damage>(payload) }) else {
                    return Err(Error::BadArg);
                };
                f(p, &mut Ctx::new(raw, t), &mut ShootableDamage::new(d)).into_result()
            }),
        )
    }

    /// Adds a GUI action: a `.gui` script that names `name` in a button's `Action` or a window's
    /// `OnActivate`, `OnProcess`, `OnSelected` (...) line calls `f`. `name` is `[a-z0-9_]` (upper case
    /// is folded; the game matches without regard to case); a name the game already has is refused when
    /// the host makes the GUI (plugins.log says so), and of two plugins with one name the later in load
    /// order has it.
    ///
    /// `Err(Unsupported)` on a host without `bh.gui` or past its limit (64 actions), `Err(BadArg)` for an
    /// invalid name or one this plugin already has.
    pub fn on_gui_action<R: CallbackReturn>(
        &mut self,
        name: &str,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>, &GuiAction<'_>) -> R + 'static,
    ) -> Result<()> {
        let register = field!(self.rt().t.gui, sys::bh_gui_v0, register_action).ok_or(Error::Unsupported)?;
        self.register_gui(
            register,
            "gui action",
            name,
            Box::new(move |p, t, raw, payload| {
                // SAFETY: the host passes an action's callback a bh_gui_action, alive for the call.
                let Some(a) = (unsafe { payload_ref::<sys::bh_gui_action>(payload) }) else {
                    return Err(Error::BadArg);
                };
                f(p, &mut Ctx::new(raw, t), &GuiAction::new(a)).into_result()
            }),
        )
    }

    /// Adds a GUI query: the game calls `f` for a value each time it draws or updates a window whose
    /// script names `name` (`Text ? name`, `State ? name`...). `f` answers with one of [`GuiQuery`]'s
    /// setters, for the [`kind`](GuiQuery::kind) asked; if it doesn't, the window keeps what it had.
    /// Names and errors as for [`on_gui_action`](Self::on_gui_action).
    pub fn on_gui_query<R: CallbackReturn>(
        &mut self,
        name: &str,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>, &mut GuiQuery<'_>) -> R + 'static,
    ) -> Result<()> {
        let register = field!(self.rt().t.gui, sys::bh_gui_v0, register_query).ok_or(Error::Unsupported)?;
        self.register_gui(
            register,
            "gui query",
            name,
            Box::new(move |p, t, raw, payload| {
                // SAFETY: the host passes a query's callback a bh_gui_query it owns for the call, whose out
                // fields the callback writes (bh_plugin.h, bh_gui_query); nothing else touches it meanwhile.
                let Some(q) = (unsafe { payload_mut::<sys::bh_gui_query>(payload) }) else {
                    return Err(Error::BadArg);
                };
                f(p, &mut Ctx::new(raw, t), &mut GuiQuery::new(q)).into_result()
            }),
        )
    }

    /// Filters the pads each frame, after the game reads them and before it uses them.
    pub fn on_input<R: CallbackReturn>(
        &mut self,
        order: i32,
        mut f: impl FnMut(&mut P, &mut Ctx<'_>, &mut Input<'_>) -> R + 'static,
    ) -> Result<()> {
        self.subscribe(
            sys::BH_FL_INPUT,
            "input filter",
            order,
            Box::new(move |p, t, raw, payload| {
                // SAFETY: as for on_damage, with a bh_input.
                let Some(i) = (unsafe { payload_mut::<sys::bh_input>(payload) }) else {
                    return Err(Error::BadArg);
                };
                f(p, &mut Ctx::new(raw, t), &mut Input::new(i)).into_result()
            }),
        )
    }

    fn subscribe(&mut self, event: u32, name: &'static str, order: i32, h: Handler<P>) -> Result<()> {
        let subscribe = field!(self.rt().t.core, sys::bh_core, subscribe).ok_or(Error::Unsupported)?;
        let user = self.add_handler(Cow::Borrowed(name), h);
        // SAFETY: host and core are init's; user stays valid as long as the runtime (it is never
        // removed from subs), and the host drops subscriptions before it would outlive that.
        Error::check(unsafe { subscribe(self.rt().t.host, event, order, Some(trampoline::<P>), user) })
    }

    fn register_gui(&mut self, register: GuiRegisterFn, what: &str, name: &str, h: Handler<P>) -> Result<()> {
        let user = self.add_handler(Cow::Owned(format!("{what} {name}")), h);
        // SAFETY: host is init's and the table came from its get_interface; the host copies the name
        // before returning; user stays valid as for subscribe, and the host calls a GUI callback only
        // while the plugin is loaded, as it does a subscriber.
        Error::check(unsafe { register(self.rt().t.host, crate::to_bh_str(name), Some(trampoline::<P>), user) })
    }

    /// Keeps `h` and returns the `user` pointer that names it for the trampoline.
    fn add_handler(&mut self, event: Cow<'static, str>, h: Handler<P>) -> *mut c_void {
        let rt = self.rt();
        let index = {
            let mut inner = rt.cell.borrow_mut();
            inner.handlers.push(h);
            inner.handlers.len() - 1
        };
        let mut subs = rt.subs.borrow_mut();
        subs.push(Box::new(SubRec {
            rt: self.rt,
            index,
            event,
        }));
        // The box's address, which never moves.
        let rec: &SubRec<P> = subs.last().expect("just pushed");
        ptr::from_ref(rec).cast_mut().cast::<c_void>()
    }
}

/// `bh_gui_v0.register_action` and `register_query`.
type GuiRegisterFn = unsafe extern "C" fn(*mut sys::bh_host, sys::bh_str, sys::bh_event_fn, *mut c_void) -> i32;

/// A payload as `T`, if it is there and its `size` covers `T` (a payload from an older host can be
/// shorter; then the callback isn't run).
///
/// # Safety
/// `payload` must be NULL or point at a `T`-like payload starting with its `uint32_t size`, alive for
/// the call.
unsafe fn payload_ref<'a, T>(payload: *const c_void) -> Option<&'a T> {
    if payload.is_null() {
        return None;
    }
    // SAFETY: per the contract, the payload starts with its size.
    let size = unsafe { ptr::read(payload.cast::<u32>()) } as usize;
    // SAFETY: size covers T, and the host keeps the payload alive for the call.
    (size >= core::mem::size_of::<T>()).then(|| unsafe { &*payload.cast::<T>() })
}

/// As [`payload_ref`], mutable: for a filter's payload, which the host owns for the call and lets the
/// subscriber change.
///
/// # Safety
/// As for `payload_ref`, and nothing else may access the payload during the call.
unsafe fn payload_mut<'a, T>(payload: *const c_void) -> Option<&'a mut T> {
    // SAFETY: per the contract.
    unsafe { payload_ref::<T>(payload) }?;
    // SAFETY: the ABI makes a filter's payload writable for its subscriber (bh_plugin.h, Filters).
    Some(unsafe { &mut *payload.cast_mut().cast::<T>() })
}

/// Where `export_plugin!` keeps the plugin's runtime.
#[doc(hidden)]
pub struct Slot(AtomicPtr<c_void>);

impl Slot {
    #[allow(clippy::new_without_default)]
    pub const fn new() -> Slot {
        Slot(AtomicPtr::new(ptr::null_mut()))
    }
}

/// The descriptor a plugin exports; a newtype because a `static` must be `Sync`.
#[doc(hidden)]
#[repr(transparent)]
pub struct Desc(sys::bh_plugin_desc);

// SAFETY: the descriptor is immutable and points only at 'static data and functions.
unsafe impl Sync for Desc {}

type InitFn = unsafe extern "C" fn(*mut sys::bh_host, *const sys::bh_core) -> i32;
type ShutdownFn = unsafe extern "C" fn(*mut sys::bh_host);

impl Desc {
    /// `id` and `version` must end in a NUL (the macro appends one).
    pub const fn new(id: &'static str, version: &'static str, init: InitFn, shutdown: ShutdownFn) -> Desc {
        Desc(sys::bh_plugin_desc {
            size: core::mem::size_of::<sys::bh_plugin_desc>() as u32,
            abi_major: sys::BH_ABI_MAJOR,
            abi_minor: sys::BH_ABI_MINOR,
            id: id.as_ptr().cast(),
            version: version.as_ptr().cast(),
            init: Some(init),
            shutdown: Some(shutdown),
        })
    }

    pub const fn as_ptr(&'static self) -> *const sys::bh_plugin_desc {
        &self.0
    }
}

/// Whether `id` is a valid plugin id: `[a-z0-9_-]+`, checked when the plugin compiles.
pub const fn valid_id(id: &str) -> bool {
    let b = id.as_bytes();
    if b.is_empty() {
        return false;
    }
    let mut i = 0;
    while i < b.len() {
        let c = b[i];
        if !(c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'_' || c == b'-') {
            return false;
        }
        i += 1;
    }
    true
}

// --- The panic guard -------------------------------------------------------------------------------

thread_local! {
    /// Nonzero while plugin code runs under the guard on this thread.
    static GUARD_DEPTH: Cell<u32> = const { Cell::new(0) };
    /// The last panic's message and location, recorded by the hook.
    static LAST_PANIC: RefCell<Option<String>> = const { RefCell::new(None) };
    /// The plugin whose code runs on this thread, for the `log` backend.
    static CURRENT: Cell<(*mut sys::bh_host, *const sys::bh_core)> = const { Cell::new((ptr::null_mut(), ptr::null())) };
}

/// The last plugin initialised, for log lines from threads that run no callback.
static FALLBACK_HOST: AtomicPtr<sys::bh_host> = AtomicPtr::new(ptr::null_mut());
static FALLBACK_CORE: AtomicPtr<sys::bh_core> = AtomicPtr::new(ptr::null_mut());

static HOOK: Once = Once::new();

fn install_hook() {
    HOOK.call_once(|| {
        let prev = std::panic::take_hook();
        std::panic::set_hook(Box::new(move |info| {
            if GUARD_DEPTH.with(Cell::get) > 0 {
                let msg = info.payload_as_str().unwrap_or("(a non-string payload)");
                let text = match info.location() {
                    Some(l) => format!("{msg} (at {}:{}:{})", l.file(), l.line(), l.column()),
                    None => msg.to_owned(),
                };
                LAST_PANIC.with(|p| *p.borrow_mut() = Some(text));
            } else {
                prev(info);
            }
        }));
        let _ = log::set_logger(&LOGGER);
        log::set_max_level(log::LevelFilter::Debug);
    });
}

/// Runs plugin code: `Ok` with its result, or `Err(BH_ERR_PANIC)` after logging a panic. Once a plugin
/// has panicked, its code never runs again.
fn guard(t: &Tables, what: &str, poisoned: &Cell<bool>, f: impl FnOnce() -> Result<()>) -> Result<Result<()>, i32> {
    if poisoned.get() {
        return Err(sys::BH_ERR_PANIC);
    }
    install_hook();
    let prev = CURRENT.with(|c| c.replace((t.host, t.core)));
    GUARD_DEPTH.with(|d| d.set(d.get() + 1));
    let r = catch_unwind(AssertUnwindSafe(f));
    GUARD_DEPTH.with(|d| d.set(d.get() - 1));
    CURRENT.with(|c| c.set(prev));
    match r {
        Ok(r) => Ok(r),
        Err(payload) => {
            poisoned.set(true);
            let msg = LAST_PANIC.with(|p| p.borrow_mut().take()).unwrap_or_else(|| {
                payload
                    .downcast_ref::<&str>()
                    .map(|s| (*s).to_owned())
                    .or_else(|| payload.downcast_ref::<String>().cloned())
                    .unwrap_or_else(|| "(a non-string payload)".to_owned())
            });
            // Dropping the payload runs plugin code too; a panic there must not escape either.
            let _ = catch_unwind(AssertUnwindSafe(move || drop(payload)));
            t.log(sys::BH_LOG_ERROR, &format!("panic in {what}: {msg}"));
            Err(sys::BH_ERR_PANIC)
        }
    }
}

// --- init, shutdown and the trampoline -----------------------------------------------------------

/// The plugin's `init`. Checks the host's ABI version and tables, then runs `P::init` under the guard.
///
/// # Safety
/// `host` and `core` must be what the host passes to a plugin's init.
#[doc(hidden)]
pub unsafe fn init<P: Plugin>(
    slot: &'static Slot,
    id: &'static str,
    host: *mut sys::bh_host,
    core: *const sys::bh_core,
) -> i32 {
    if host.is_null() || core.is_null() {
        return sys::BH_ERR_BAD_ARG;
    }
    let early = Tables {
        host,
        core,
        game: ptr::null(),
        render2d: ptr::null(),
        creature: ptr::null(),
        level: ptr::null(),
        gui: ptr::null(),
    };
    // SAFETY: core is non-NULL and the host fills in at least size, abi_major and abi_minor.
    let (size, major, minor) = unsafe { ((*core).size, (*core).abi_major, (*core).abi_minor) };
    if major != sys::BH_ABI_MAJOR || minor < sys::BH_ABI_MINOR {
        early.log(
            sys::BH_LOG_ERROR,
            &format!(
                "{id}: built for plugin ABI {}.{}, but the host has {major}.{minor}",
                sys::BH_ABI_MAJOR,
                sys::BH_ABI_MINOR
            ),
        );
        return sys::BH_ERR_UNSUPPORTED;
    }
    if (size as usize) < core::mem::size_of::<sys::bh_core>() {
        early.log(
            sys::BH_LOG_ERROR,
            &format!("{id}: the host's core table is too short ({size} bytes)"),
        );
        return sys::BH_ERR_UNSUPPORTED;
    }
    let get = |name: &[u8], version: u32| -> *const c_void {
        match field!(core, sys::bh_core, get_interface) {
            // SAFETY: name is NUL-terminated (the BH_IFACE_* constants are).
            Some(f) => unsafe { f(host, name.as_ptr().cast(), version) },
            None => ptr::null(),
        }
    };
    let t = Tables {
        host,
        core,
        game: get(sys::BH_IFACE_GAME, 0).cast(),
        render2d: get(sys::BH_IFACE_RENDER2D, 0).cast(),
        creature: get(sys::BH_IFACE_CREATURE, 0).cast(),
        level: get(sys::BH_IFACE_LEVEL, 0).cast(),
        gui: get(sys::BH_IFACE_GUI, 0).cast(),
    };
    // bh.game v0 and bh.render2d v0 are part of ABI 0.1: Ctx's game accessors rely on bh.game being whole.
    // SAFETY: a non-NULL table has at least its size field.
    let game_size = if t.game.is_null() {
        0
    } else {
        (unsafe { (*t.game).size }) as usize
    };
    if game_size < core::mem::size_of::<sys::bh_game_v0>() || t.render2d.is_null() {
        t.log(
            sys::BH_LOG_ERROR,
            &format!("{id}: the host lacks bh.game or bh.render2d version 0"),
        );
        return sys::BH_ERR_UNSUPPORTED;
    }
    if !slot.0.load(Ordering::Acquire).is_null() {
        t.log(sys::BH_LOG_ERROR, &format!("{id}: init called twice"));
        return sys::BH_ERR_BAD_ARG;
    }

    let rt = Box::new(Runtime::<P> {
        id,
        t,
        cell: RefCell::new(Inner {
            plugin: None,
            handlers: Vec::new(),
        }),
        poisoned: Cell::new(false),
        subs: RefCell::new(Vec::new()),
    });
    let rt_ptr: *const Runtime<P> = &*rt;
    let r = guard(&rt.t, "init", &rt.poisoned, || {
        let mut reg = Registrar::<P> {
            rt: rt_ptr,
            _not_send: PhantomData,
        };
        let plugin = P::init(&mut reg)?;
        rt.cell.borrow_mut().plugin = Some(plugin);
        Ok(())
    });
    let code = match r {
        Ok(Ok(())) => {
            FALLBACK_HOST.store(host, Ordering::Release);
            FALLBACK_CORE.store(core.cast_mut(), Ordering::Release);
            slot.0.store(Box::into_raw(rt).cast(), Ordering::Release);
            return 0;
        }
        Ok(Err(e)) => {
            t.log(sys::BH_LOG_ERROR, &format!("{id}: init failed: {e}"));
            e.code()
        }
        Err(code) => code,
    };
    // The host drops what init registered, so the closures can go.
    let _ = catch_unwind(AssertUnwindSafe(move || drop(rt)));
    code
}

/// The plugin's `shutdown`: runs `P::shutdown` under the guard and drops the plugin's state.
///
/// # Safety
/// Called by the host, once, after a successful init.
#[doc(hidden)]
pub unsafe fn shutdown<P: Plugin>(slot: &'static Slot, _host: *mut sys::bh_host) {
    let p = slot.0.swap(ptr::null_mut(), Ordering::AcqRel).cast::<Runtime<P>>();
    if p.is_null() {
        return;
    }
    // SAFETY: init stored a Box<Runtime<P>> here and nothing else frees it.
    let rt = unsafe { Box::from_raw(p) };
    let _ = guard(&rt.t, "shutdown", &rt.poisoned, || {
        let plugin = rt.cell.borrow_mut().plugin.take();
        if let Some(mut plugin) = plugin {
            plugin.shutdown();
        }
        Ok(())
    });
    let _ = catch_unwind(AssertUnwindSafe(move || drop(rt)));
}

/// The `bh_event_fn` every subscription and GUI callback gets; `user` is its SubRec.
unsafe extern "C" fn trampoline<P: Plugin>(ctx: *mut sys::bh_ctx, payload: *const c_void, user: *mut c_void) -> i32 {
    if user.is_null() {
        return sys::BH_ERR_BAD_ARG;
    }
    // SAFETY: user is a SubRec this SDK passed to subscribe; it lives as long as its runtime, and the
    // host calls no callback after shutdown.
    let rec = unsafe { &*user.cast::<SubRec<P>>() };
    // SAFETY: as above, the runtime outlives its subscriptions.
    let rt = unsafe { &*rec.rt };
    let r = guard(&rt.t, &rec.event, &rt.poisoned, || {
        let mut inner = rt.cell.try_borrow_mut().expect("a callback re-entered its plugin");
        let Inner { plugin, handlers } = &mut *inner;
        let plugin = plugin.as_mut().expect("a callback ran before init returned");
        (handlers[rec.index])(plugin, &rt.t, ctx, payload)
    });
    match r {
        Ok(Ok(())) => 0,
        Ok(Err(e)) => {
            rt.t.log(sys::BH_LOG_WARN, &format!("{} callback: {e}", rec.event));
            0
        }
        Err(code) => code,
    }
}

// --- The log backend ------------------------------------------------------------------------------

struct Logger;
static LOGGER: Logger = Logger;

impl log::Log for Logger {
    fn enabled(&self, _: &log::Metadata<'_>) -> bool {
        true
    }

    fn log(&self, record: &log::Record<'_>) {
        let (mut host, mut core) = CURRENT.with(Cell::get);
        if host.is_null() {
            host = FALLBACK_HOST.load(Ordering::Acquire);
            core = FALLBACK_CORE.load(Ordering::Acquire);
        }
        if host.is_null() || core.is_null() {
            return;
        }
        let level = match record.level() {
            log::Level::Error => sys::BH_LOG_ERROR,
            log::Level::Warn => sys::BH_LOG_WARN,
            log::Level::Info => sys::BH_LOG_INFO,
            log::Level::Debug | log::Level::Trace => sys::BH_LOG_DEBUG,
        };
        let t = Tables {
            host,
            core,
            game: ptr::null(),
            render2d: ptr::null(),
            creature: ptr::null(),
            level: ptr::null(),
            gui: ptr::null(),
        };
        t.log(level, &record.args().to_string());
    }

    fn flush(&self) {}
}
