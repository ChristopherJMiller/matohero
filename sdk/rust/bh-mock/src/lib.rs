//! A mock plugin host: the core table and the `bh.game`, `bh.render2d` and `bh.creature` tables, the
//! ABI 0.2 events and filters and per-plugin configuration, and ABI 0.3's `bh.level` (named creatures,
//! shootables, puzzles), the shootable damage filter and `bh.gui` (actions and queries for `.gui`
//! scripts), implemented in Rust with no game, so `cargo test` can load plugins and drive them.
//!
//! It is written against `bh_plugin.h` alone (through `bh-sys`) and shares no code with the plugin SDK
//! (`bh`), as the game's host won't: a test that passes here exercises the ABI, not one crate talking to
//! itself. It does what plugins.md asks of the real host: it checks a plugin's descriptor and ABI
//! version before calling it, runs subscribers in order, disables a plugin whose callback fails (its GUI
//! actions and queries then do nothing), gives creatures and shootables generation-checked handles,
//! defers writes to the safe point after the frame event, takes GUI registrations only during the
//! plugin's own init, and refuses a `bh_ctx` outside its callback or off the main thread. It records
//! log lines, draws and misuse for tests to check.
//!
//! ```ignore
//! let host = bh_mock::Host::new();
//! host.load_library(path_to_libhello_so, "hello")?;
//! host.game_ready();
//! host.run_frame();
//! assert!(host.texts().iter().any(|t| t.starts_with("Hello from Rust")));
//! ```
#![deny(unsafe_op_in_unsafe_fn)]

use std::cell::{Cell, RefCell};
use std::ffi::{CStr, c_char, c_void};
use std::fmt;
use std::sync::Mutex;
use std::thread::{self, ThreadId};

pub use bh_sys as sys;

/// How the mock host presents itself.
#[derive(Clone, Debug)]
pub struct Config {
    /// The ABI version the host reports in `bh_core`.
    pub abi_major: u32,
    /// The ABI minor version the host reports.
    pub abi_minor: u32,
    /// Whether `load` checks the descriptor's ABI version (off to test the SDK's own check).
    pub check_abi: bool,
    /// Whether `get_interface` offers `bh.creature`.
    pub creatures: bool,
    /// The `size` the `bh.render2d` table reports: less than the struct to play an older host.
    pub render2d_size: u32,
    /// The `size` the `bh.creature` table reports.
    pub creature_size: u32,
    /// Whether `get_interface` offers `bh.level` (ABI 0.3).
    pub level: bool,
    /// The `size` the `bh.level` table reports.
    pub level_size: u32,
    /// Whether `get_interface` offers `bh.gui` (ABI 0.3).
    pub gui: bool,
    /// The `size` the `bh.gui` table reports.
    pub gui_size: u32,
    /// The size of the host's buffer for a GUI query's text answer (0: no buffer, `text` is NULL).
    pub gui_text_cap: u32,
}

impl Default for Config {
    fn default() -> Config {
        Config {
            abi_major: sys::BH_ABI_MAJOR,
            abi_minor: sys::BH_ABI_MINOR,
            check_abi: true,
            creatures: true,
            render2d_size: size_of::<sys::bh_render2d_v0>() as u32,
            creature_size: size_of::<sys::bh_creature_v0>() as u32,
            level: true,
            level_size: size_of::<sys::bh_level_v0>() as u32,
            gui: true,
            gui_size: size_of::<sys::bh_gui_v0>() as u32,
            gui_text_cap: 256,
        }
    }
}

/// A plugin's index in load order.
pub type PluginId = usize;

/// Why `load` refused a plugin.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum LoadError {
    /// The library or its entry point could not be opened.
    Library(String),
    /// The descriptor is missing, too short or malformed.
    BadDescriptor(String),
    /// The plugin's ABI version doesn't fit the host's: majors differ, or the plugin's minor is newer.
    AbiMismatch {
        /// The plugin's (major, minor).
        plugin: (u32, u32),
        /// The host's (major, minor).
        host: (u32, u32),
    },
    /// The descriptor's id isn't the manifest's.
    IdMismatch {
        /// The manifest's id.
        expected: String,
        /// The descriptor's id.
        found: String,
    },
    /// The plugin's init returned an error.
    InitFailed(i32),
}

impl fmt::Display for LoadError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            LoadError::Library(e) => write!(f, "library: {e}"),
            LoadError::BadDescriptor(e) => write!(f, "bad descriptor: {e}"),
            LoadError::AbiMismatch { plugin, host } => {
                write!(
                    f,
                    "built for ABI {}.{}, the host has {}.{}",
                    plugin.0, plugin.1, host.0, host.1
                )
            }
            LoadError::IdMismatch { expected, found } => write!(f, "id is {found:?}, the manifest says {expected:?}"),
            LoadError::InitFailed(code) => write!(f, "init returned {code}"),
        }
    }
}

impl std::error::Error for LoadError {}

/// A plugin's state in the host.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum PluginState {
    /// Inside init.
    Loading,
    /// Loaded and called.
    Enabled,
    /// Disabled after a callback failed; never called again, never shut down, never unloaded.
    Disabled(String),
    /// Its init failed.
    Failed(String),
    /// Shut down at exit.
    Shutdown,
}

/// A line written through `bh_core.log`, or by the host itself (plugin `"host"`).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct LogLine {
    /// The plugin's id, or `"host"`.
    pub plugin: String,
    /// `BH_LOG_*`.
    pub level: u32,
    /// The message.
    pub text: String,
}

impl fmt::Display for LogLine {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        let level = match self.level {
            sys::BH_LOG_ERROR => "error",
            sys::BH_LOG_WARN => "warn",
            sys::BH_LOG_INFO => "info",
            _ => "debug",
        };
        write!(f, "[{}] {level}: {}", self.plugin, self.text)
    }
}

/// Something a plugin drew in `render_2d`.
#[derive(Clone, Debug, PartialEq)]
pub enum Draw {
    /// `bh.render2d.text`
    Text {
        /// Who drew it.
        plugin: String,
        /// The frame it was drawn in.
        frame: u32,
        /// x on the 640x480 virtual screen.
        x: i32,
        /// y
        y: i32,
        /// 0xRRGGBBAA
        rgba: u32,
        /// The text.
        text: String,
    },
    /// `bh.render2d.rect`
    Rect {
        /// Who drew it.
        plugin: String,
        /// The frame it was drawn in.
        frame: u32,
        /// x, y, w, h on the 640x480 virtual screen.
        rect: (i32, i32, i32, i32),
        /// 0xRRGGBBAA
        rgba: u32,
    },
}

/// A GUI action's parameter, for [`Host::call_gui_action`] (`BH_GUIP_*`).
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum GuiArg {
    /// `BH_GUIP_NONE`
    None,
    /// `BH_GUIP_INT`
    Int(i32),
    /// `BH_GUIP_TEXT`
    Text(String),
    /// `BH_GUIP_WINDOW`: a window's name.
    Window(String),
    /// `BH_GUIP_ICON`: an icon's name.
    Icon(String),
    /// A kind no host has yet, with `param_int` 0 and `param_text` empty.
    Unknown(u32),
}

/// A GUI query's answer, from [`Host::gui_query`].
#[derive(Clone, Debug, PartialEq)]
pub enum GuiAnswer {
    /// `BH_GUIQ_TEXT`: the text the plugin wrote into the host's buffer.
    Text(String),
    /// `BH_GUIQ_POSX` to `BH_GUIQ_ANGLE`: `float_value`.
    Float(f32),
    /// `BH_GUIQ_STATE`: `int_value`.
    Int(i32),
}

const CREATURE_SLOTS: usize = 48; // CreatureList::memblk: 48 blocks (creaturemgr.cpp:1300)
const SHOOTABLE_SLOTS: usize = 1 << sys::BH_HANDLE_SLOT_BITS;
const GEN_MASK: u32 = (1 << (32 - sys::BH_HANDLE_SLOT_BITS)) - 1;
/// bh.gui's limit: actions and queries each, over all plugins.
const GUI_LIMIT: usize = 64;
/// The `event` of a GUI callback's ctx (not an ABI event).
const GUI_ACTION: u32 = 0x1_0001;
const GUI_QUERY: u32 = 0x1_0002;

type EventFn = unsafe extern "C" fn(*mut sys::bh_ctx, *const c_void, *mut c_void) -> i32;

#[derive(Clone)]
struct Creature {
    health: i32,
    max_health: i32,
    position: sys::bh_vec3,
    name: String,
    /// The name the level's AI knows it by (find_creature), if any.
    ai_name: Option<String>,
}

#[derive(Clone)]
struct Shootable {
    name: String,
    position: sys::bh_vec3,
    hits: i32,
    active: bool,
    triggered: bool,
    room: i32,
}

#[derive(Clone, Default)]
struct ShootableSlot {
    generation: u32,
    live: Option<Shootable>,
}

/// A GUI action or query a plugin registered.
struct GuiEntry {
    plugin: PluginId,
    query: bool,
    /// The name folded to lower case: what the host matches and passes in the payload.
    key: String,
    f: EventFn,
    user: *mut c_void,
}

#[derive(Clone, Default)]
struct CreatureSlot {
    generation: u32,
    live: Option<Creature>,
}

struct PluginRec {
    id: String,
    dir: String,
    obj: Box<HostObj>,
    desc: *const sys::bh_plugin_desc,
    state: PluginState,
}

#[derive(Clone, Copy)]
struct Sub {
    plugin: PluginId,
    event: u32,
    order: i32,
    seq: u64,
    f: EventFn,
    user: *mut c_void,
}

/// What a `bh_host *` points at.
struct HostObj {
    inner: *const HostInner,
    index: PluginId,
}

/// What a `bh_ctx *` points at. Kept after its callback (in `State::ctxs`) so a plugin that keeps one is
/// caught, not a use-after-free.
struct CtxObj {
    inner: *const HostInner,
    plugin: PluginId,
    event: u32,
    live: Cell<bool>,
}

#[derive(Default)]
struct State {
    plugins: Vec<PluginRec>,
    subs: Vec<Sub>,
    next_seq: u64,
    initializing: Option<PluginId>,
    frame_count: u32,
    frame_time: f32,
    paused: bool,
    level: Option<String>,
    draws: Vec<Draw>,
    creatures: Vec<CreatureSlot>,
    player: sys::bh_creature,
    deferred: Vec<(sys::bh_creature, i32)>,
    violations: Vec<String>,
    ctxs: Vec<Box<CtxObj>>,
    shut_down: bool,
    /// (plugin id, key, BH_CFG_* type, value): what config_get serves.
    config: Vec<(String, String, u32, String)>,
    shootables: Vec<ShootableSlot>,
    /// The level's puzzles: name and state.
    puzzles: Vec<(String, sys::bh_puzzle_state)>,
    gui: Vec<GuiEntry>,
}

struct HostInner {
    cfg: Config,
    core: sys::bh_core,
    game: sys::bh_game_v0,
    render2d: sys::bh_render2d_v0,
    creature: sys::bh_creature_v0,
    level: sys::bh_level_v0,
    gui: sys::bh_gui_v0,
    main_thread: ThreadId,
    /// bh_core.log may be called from any thread, so the log has its own lock.
    log: Mutex<Vec<LogLine>>,
    st: RefCell<State>,
}

/// The mock host. Single-threaded: create it on the thread that plays the game's main thread.
pub struct Host {
    inner: Box<HostInner>,
}

impl Default for Host {
    fn default() -> Host {
        Host::new()
    }
}

impl Host {
    /// A host with the SDK's ABI version and every table.
    pub fn new() -> Host {
        Host::with_config(Config::default())
    }

    /// A host configured to play an older or different host.
    pub fn with_config(cfg: Config) -> Host {
        let inner = Box::new(HostInner {
            core: sys::bh_core {
                size: size_of::<sys::bh_core>() as u32,
                abi_major: cfg.abi_major,
                abi_minor: cfg.abi_minor,
                log: Some(core_log),
                subscribe: Some(core_subscribe),
                plugin_dir: Some(core_plugin_dir),
                get_interface: Some(core_get_interface),
                config_get: Some(core_config_get),
            },
            game: sys::bh_game_v0 {
                size: size_of::<sys::bh_game_v0>() as u32,
                frame_count: Some(game_frame_count),
                frame_time: Some(game_frame_time),
                paused: Some(game_paused),
                level_name: Some(game_level_name),
            },
            render2d: sys::bh_render2d_v0 {
                size: cfg.render2d_size,
                text: Some(r2d_text),
                rect: Some(r2d_rect),
            },
            creature: sys::bh_creature_v0 {
                size: cfg.creature_size,
                player: Some(cr_player),
                next: Some(cr_next),
                position: Some(cr_position),
                health: Some(cr_health),
                set_health: Some(cr_set_health),
                max_health: Some(cr_max_health),
                name: Some(cr_name),
            },
            level: sys::bh_level_v0 {
                size: cfg.level_size,
                find_creature: Some(lv_find_creature),
                find_shootable: Some(lv_find_shootable),
                next_shootable: Some(lv_next_shootable),
                shootable_name: Some(lv_shootable_name),
                shootable_position: Some(lv_shootable_position),
                shootable_state: Some(lv_shootable_state),
                puzzle_state: Some(lv_puzzle_state),
            },
            gui: sys::bh_gui_v0 {
                size: cfg.gui_size,
                register_action: Some(gui_register_action),
                register_query: Some(gui_register_query),
            },
            cfg,
            main_thread: thread::current().id(),
            log: Mutex::new(Vec::new()),
            st: RefCell::new(State {
                frame_time: 1.0 / 60.0,
                creatures: vec![CreatureSlot::default(); CREATURE_SLOTS],
                ..State::default()
            }),
        });
        Host { inner }
    }

    fn host_log(&self, level: u32, text: String) {
        self.inner.log.lock().unwrap().push(LogLine {
            plugin: "host".into(),
            level,
            text,
        });
    }

    /// Loads a plugin from its entry function (a plugin linked into the test), as the loader does after
    /// `GetProcAddress`/`dlsym`. `id` is the manifest's.
    pub fn load(
        &self,
        entry: unsafe extern "C" fn() -> *const sys::bh_plugin_desc,
        id: &str,
    ) -> Result<PluginId, LoadError> {
        // SAFETY: entry is a plugin's bh_plugin_entry, which takes nothing and returns a pointer.
        let desc = unsafe { entry() };
        let r = self.load_desc(desc, id);
        match &r {
            Ok(_) => self.host_log(sys::BH_LOG_INFO, format!("loaded {id}")),
            Err(e) => self.host_log(sys::BH_LOG_ERROR, format!("refused {id}: {e}")),
        }
        r
    }

    /// Opens a plugin library and loads it. The library is never closed (plugins.md 4.6).
    #[cfg(unix)]
    pub fn load_library(&self, path: &std::path::Path, id: &str) -> Result<PluginId, LoadError> {
        use std::os::unix::ffi::OsStrExt;
        unsafe extern "C" {
            fn dlopen(file: *const c_char, mode: i32) -> *mut c_void;
            fn dlsym(handle: *mut c_void, name: *const c_char) -> *mut c_void;
            fn dlerror() -> *mut c_char;
        }
        const RTLD_NOW: i32 = 2; // glibc; RTLD_LOCAL is 0
        let dlerr = || {
            // SAFETY: dlerror returns NULL or a NUL-terminated string.
            let e = unsafe { dlerror() };
            if e.is_null() {
                "unknown error".to_owned()
            } else {
                unsafe { CStr::from_ptr(e) }.to_string_lossy().into_owned()
            }
        };
        let file =
            std::ffi::CString::new(path.as_os_str().as_bytes()).map_err(|e| LoadError::Library(e.to_string()))?;
        // SAFETY: file is NUL-terminated.
        let handle = unsafe { dlopen(file.as_ptr(), RTLD_NOW) };
        if handle.is_null() {
            return Err(LoadError::Library(dlerr()));
        }
        // SAFETY: handle is open; the name is NUL-terminated.
        let sym = unsafe { dlsym(handle, sys::BH_PLUGIN_ENTRY_NAME.as_ptr().cast()) };
        if sym.is_null() {
            return Err(LoadError::Library(format!("no {}: {}", "bh_plugin_entry", dlerr())));
        }
        // SAFETY: bh_plugin_entry has this type (bh_plugin_entry_fn).
        let entry: unsafe extern "C" fn() -> *const sys::bh_plugin_desc = unsafe { std::mem::transmute(sym) };
        self.load(entry, id)
    }

    fn load_desc(&self, desc: *const sys::bh_plugin_desc, expected: &str) -> Result<PluginId, LoadError> {
        let inner = &*self.inner;
        if desc.is_null() {
            return Err(LoadError::BadDescriptor("bh_plugin_entry returned NULL".into()));
        }
        // SAFETY: a non-NULL descriptor has at least its size field.
        let size = unsafe { (*desc).size } as usize;
        if size < size_of::<sys::bh_plugin_desc>() {
            return Err(LoadError::BadDescriptor(format!(
                "{size} bytes, ABI {}.{}'s descriptor is {}",
                sys::BH_ABI_MAJOR,
                sys::BH_ABI_MINOR,
                size_of::<sys::bh_plugin_desc>()
            )));
        }
        // SAFETY: size covers the whole 0.1 descriptor.
        let d = unsafe { &*desc };
        let host = (inner.cfg.abi_major, inner.cfg.abi_minor);
        let plugin = (d.abi_major, d.abi_minor);
        if inner.cfg.check_abi && (plugin.0 != host.0 || plugin.1 > host.1) {
            return Err(LoadError::AbiMismatch { plugin, host });
        }
        if d.id.is_null() {
            return Err(LoadError::BadDescriptor("no id".into()));
        }
        // SAFETY: id is a NUL-terminated string that lives as long as the library.
        let id = unsafe { CStr::from_ptr(d.id) }.to_string_lossy().into_owned();
        if id.is_empty()
            || !id
                .bytes()
                .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit() || c == b'_' || c == b'-')
        {
            return Err(LoadError::BadDescriptor(format!("id {id:?} is not [a-z0-9_-]+")));
        }
        if id != expected {
            return Err(LoadError::IdMismatch {
                expected: expected.into(),
                found: id,
            });
        }
        let init = d.init.ok_or_else(|| LoadError::BadDescriptor("no init".into()))?;

        let (index, obj) = {
            let mut st = inner.st.borrow_mut();
            let index = st.plugins.len();
            let obj = Box::new(HostObj { inner, index });
            let raw = std::ptr::from_ref::<HostObj>(&obj).cast_mut().cast::<sys::bh_host>();
            st.plugins.push(PluginRec {
                id: id.clone(),
                dir: format!("plugins/{id}/"),
                obj,
                desc,
                state: PluginState::Loading,
            });
            st.initializing = Some(index);
            (index, raw)
        };
        // SAFETY: obj and core live as long as the host; no RefCell borrow is held across the call.
        let code = unsafe { init(obj, &inner.core) };
        let mut st = inner.st.borrow_mut();
        st.initializing = None;
        if code != 0 {
            st.subs.retain(|s| s.plugin != index);
            st.gui.retain(|g| g.plugin != index);
            st.plugins[index].state = PluginState::Failed(format!("init returned {code}"));
            return Err(LoadError::InitFailed(code));
        }
        st.plugins[index].state = PluginState::Enabled;
        Ok(index)
    }

    fn fire(&self, event: u32) {
        self.fire_with(event, std::ptr::null_mut());
    }

    /// Runs every enabled subscriber of `event` in order with `payload` (a filter's may be changed).
    fn fire_with(&self, event: u32, payload: *mut c_void) {
        let inner = &*self.inner;
        let mut list: Vec<(i32, PluginId, u64, Sub)> = {
            let st = inner.st.borrow();
            st.subs
                .iter()
                .filter(|s| s.event == event && st.plugins[s.plugin].state == PluginState::Enabled)
                .map(|s| (s.order, s.plugin, s.seq, *s))
                .collect()
        };
        // Lower order first, then load order, then subscription order (plugins.md 2.5).
        list.sort_by_key(|(order, plugin, seq, _)| (*order, *plugin, *seq));
        for (_, plugin, _, sub) in list {
            if inner.st.borrow().plugins[plugin].state != PluginState::Enabled {
                continue; // disabled by an earlier callback this round
            }
            // SAFETY: the plugin subscribed f with user.
            unsafe { self.call(plugin, event, event_name(event), sub.f, payload, sub.user) };
        }
    }

    /// Calls one of a plugin's callbacks with a ctx that is live for the call only, and disables the
    /// plugin if the callback fails. Returns its status.
    ///
    /// # Safety
    /// `f` and `user` must be what the plugin registered, and `payload` what the callback expects.
    unsafe fn call(
        &self,
        plugin: PluginId,
        event: u32,
        what: &str,
        f: EventFn,
        payload: *mut c_void,
        user: *mut c_void,
    ) -> i32 {
        let inner = &*self.inner;
        let ctx = Box::new(CtxObj {
            inner,
            plugin,
            event,
            live: Cell::new(true),
        });
        let raw = std::ptr::from_ref::<CtxObj>(&ctx).cast_mut().cast::<sys::bh_ctx>();
        // SAFETY: per the contract; ctx is live for the call and no RefCell borrow is held across it.
        let code = unsafe { f(raw, payload.cast_const(), user) };
        ctx.live.set(false);
        inner.st.borrow_mut().ctxs.push(ctx);
        if code != 0 {
            self.disable(plugin, format!("its {what} callback returned {code}"));
        }
        code
    }

    fn disable(&self, plugin: PluginId, reason: String) {
        let id = {
            let mut st = self.inner.st.borrow_mut();
            st.subs.retain(|s| s.plugin != plugin);
            st.plugins[plugin].state = PluginState::Disabled(reason.clone());
            st.plugins[plugin].id.clone()
        };
        self.host_log(sys::BH_LOG_ERROR, format!("disabled {id}: {reason}"));
    }

    /// Fires `BH_EV_GAME_READY`.
    pub fn game_ready(&self) {
        self.fire(sys::BH_EV_GAME_READY);
    }

    /// One game frame's logic: counts the frame, fires `BH_EV_FRAME`, then applies the deferred writes
    /// (the safe point).
    pub fn frame(&self) {
        self.inner.st.borrow_mut().frame_count += 1;
        self.fire(sys::BH_EV_FRAME);
        let mut st = self.inner.st.borrow_mut();
        for (h, health) in std::mem::take(&mut st.deferred) {
            if let Some(c) = live_mut(&mut st, h) {
                c.health = health;
            }
        }
    }

    /// Fires `BH_EV_RENDER_2D`.
    pub fn render_2d(&self) {
        self.fire(sys::BH_EV_RENDER_2D);
    }

    /// `frame` then `render_2d`, as the game's loop does.
    pub fn run_frame(&self) {
        self.frame();
        self.render_2d();
    }

    /// Sets the current level (`None`: no level).
    pub fn set_level(&self, name: Option<&str>) {
        self.inner.st.borrow_mut().level = name.map(str::to_owned);
    }

    /// Sets what `paused` reports.
    pub fn set_paused(&self, paused: bool) {
        self.inner.st.borrow_mut().paused = paused;
    }

    /// Frames counted so far.
    pub fn frame_count(&self) -> u32 {
        self.inner.st.borrow().frame_count
    }

    /// Spawns a creature in the first free slot (`NewCreature`), bumping the slot's generation, and fires
    /// `BH_EV_CREATURE_SPAWNED`. Its name is "creature" and its maximum health `health`.
    pub fn spawn_creature(&self, health: i32, position: [f32; 3]) -> sys::bh_creature {
        self.spawn_named("creature", health, health, position)
    }

    /// As [`spawn_creature`](Host::spawn_creature), with a type name and a maximum health.
    pub fn spawn_named(&self, name: &str, health: i32, max_health: i32, position: [f32; 3]) -> sys::bh_creature {
        let h = {
            let mut st = self.inner.st.borrow_mut();
            let slot = st
                .creatures
                .iter()
                .position(|c| c.live.is_none())
                .expect("the creature pool is full");
            let c = &mut st.creatures[slot];
            c.generation = bump(c.generation);
            let [x, y, z] = position;
            c.live = Some(Creature {
                health,
                max_health,
                position: sys::bh_vec3 { x, y, z },
                name: name.to_owned(),
                ai_name: None,
            });
            slot as u32 | c.generation << sys::BH_HANDLE_SLOT_BITS
        };
        self.creature_event(sys::BH_EV_CREATURE_SPAWNED, h);
        h
    }

    /// Removes a creature (`RemoveCreature`): fires `BH_EV_CREATURE_REMOVED` while it is still there,
    /// then bumps its slot's generation so its handles go stale.
    pub fn remove_creature(&self, h: sys::bh_creature) {
        if live_mut(&mut self.inner.st.borrow_mut(), h).is_none() {
            return;
        }
        self.creature_event(sys::BH_EV_CREATURE_REMOVED, h);
        let mut st = self.inner.st.borrow_mut();
        let c = &mut st.creatures[slot_of(h)];
        c.live = None;
        c.generation = bump(c.generation);
        if st.player == h {
            st.player = 0;
        }
    }

    fn creature_event(&self, event: u32, h: sys::bh_creature) {
        let mut ev = sys::bh_creature_event {
            size: size_of::<sys::bh_creature_event>() as u32,
            creature: h,
        };
        self.fire_with(event, std::ptr::from_mut(&mut ev).cast());
    }

    /// Fires `BH_EV_LEVEL_START` (set the level first with [`set_level`](Host::set_level)).
    pub fn level_start(&self) {
        self.fire(sys::BH_EV_LEVEL_START);
    }

    /// Fires `BH_EV_LEVEL_EXIT`, then ends the level's creatures and shootables as the game does: every
    /// live slot's generation is bumped (no `creature_removed`), the puzzles go, and the deferred writes
    /// are dropped.
    pub fn level_exit(&self) {
        self.fire(sys::BH_EV_LEVEL_EXIT);
        let mut st = self.inner.st.borrow_mut();
        for c in &mut st.creatures {
            if c.live.take().is_some() {
                c.generation = bump(c.generation);
            }
        }
        for s in &mut st.shootables {
            if s.live.take().is_some() {
                s.generation = bump(s.generation);
            }
        }
        st.puzzles.clear();
        st.player = 0;
        st.deferred.clear();
    }

    /// Gives a live creature the name the level's AI knows it by, which `bh.level.find_creature` finds.
    /// `false` if the handle is stale.
    pub fn name_creature(&self, h: sys::bh_creature, name: &str) -> bool {
        match live_mut(&mut self.inner.st.borrow_mut(), h) {
            Some(c) => {
                c.ai_name = Some(name.to_owned());
                true
            }
            None => false,
        }
    }

    /// Adds a shootable to the level's table, in the first free slot, bumping the slot's generation:
    /// active, not triggered, in no room (-1). It goes at [`level_exit`](Host::level_exit).
    pub fn add_shootable(&self, name: &str, position: [f32; 3], hits: i32) -> sys::bh_shootable {
        let mut st = self.inner.st.borrow_mut();
        let slot = match st.shootables.iter().position(|s| s.live.is_none()) {
            Some(slot) => slot,
            None => {
                assert!(st.shootables.len() < SHOOTABLE_SLOTS, "the shootable table is full");
                st.shootables.push(ShootableSlot::default());
                st.shootables.len() - 1
            }
        };
        let s = &mut st.shootables[slot];
        s.generation = bump(s.generation);
        let [x, y, z] = position;
        s.live = Some(Shootable {
            name: name.to_owned(),
            position: sys::bh_vec3 { x, y, z },
            hits,
            active: true,
            triggered: false,
            room: -1,
        });
        slot as u32 | s.generation << sys::BH_HANDLE_SLOT_BITS
    }

    /// Sets a shootable's state. `false` if the handle is stale.
    pub fn set_shootable(&self, s: sys::bh_shootable, hits: i32, active: bool, triggered: bool, room: i32) -> bool {
        match shootable_mut(&mut self.inner.st.borrow_mut(), s) {
            Some(sh) => {
                (sh.hits, sh.active, sh.triggered, sh.room) = (hits, active, triggered, room);
                true
            }
            None => false,
        }
    }

    /// A shootable's hits left, or `None` if it is gone.
    pub fn shootable_hits(&self, s: sys::bh_shootable) -> Option<i32> {
        shootable_mut(&mut self.inner.st.borrow_mut(), s).map(|sh| sh.hits)
    }

    /// A hit on a shootable, as `LevelManager::ShootableDamage` takes it: runs the shootable damage
    /// filter chain; unless it is cancelled (or the shootable is gone or inactive), takes the final
    /// amount off its hits, and at 0 it goes off (triggered, no longer active). Returns the payload after
    /// the chain.
    pub fn shootable_damage(
        &self,
        s: sys::bh_shootable,
        aggressor: sys::bh_creature,
        amount: i32,
        ty: u32,
    ) -> sys::bh_shootable_damage {
        let mut d = sys::bh_shootable_damage {
            size: size_of::<sys::bh_shootable_damage>() as u32,
            shootable: s,
            aggressor,
            amount,
            type_: ty,
            cancel: 0,
        };
        self.fire_with(sys::BH_FL_SHOOTABLE_DAMAGE, std::ptr::from_mut(&mut d).cast());
        if d.cancel != 0 || d.amount <= 0 {
            return d;
        }
        if let Some(sh) = shootable_mut(&mut self.inner.st.borrow_mut(), s)
            && sh.active
        {
            sh.hits = (sh.hits - d.amount).max(0);
            if sh.hits == 0 {
                (sh.active, sh.triggered) = (false, true);
            }
        }
        d
    }

    /// Sets a puzzle of the current level (in no room, -1), replacing one of the same name. It goes at
    /// [`level_exit`](Host::level_exit).
    pub fn set_puzzle(&self, name: &str, progress: i32, segments: i32, complete: bool) {
        let mut st = self.inner.st.borrow_mut();
        st.puzzles.retain(|(n, _)| !n.eq_ignore_ascii_case(name));
        st.puzzles.push((
            name.to_owned(),
            sys::bh_puzzle_state {
                size: size_of::<sys::bh_puzzle_state>() as u32,
                progress,
                segments,
                complete: complete as i32,
                room: -1,
            },
        ));
    }

    /// The GUI entry a script's name reaches: the later plugin's in load order, if two registered it.
    /// `None` if there is none, or if its plugin isn't enabled (then it does nothing).
    fn gui_entry(&self, query: bool, name: &str) -> Option<(PluginId, String, EventFn, *mut c_void)> {
        let st = self.inner.st.borrow();
        let key = name.to_ascii_lowercase();
        let e = st
            .gui
            .iter()
            .filter(|g| g.query == query && g.key == key)
            .max_by_key(|g| g.plugin)?;
        (st.plugins[e.plugin].state == PluginState::Enabled).then(|| (e.plugin, e.key.clone(), e.f, e.user))
    }

    /// A `.gui` script calls the action `name` (matched without regard to case) from the window
    /// `caller`. Returns whether a plugin's action ran.
    pub fn call_gui_action(&self, name: &str, caller: &str, param: GuiArg) -> bool {
        let Some((plugin, reg_name, f, user)) = self.gui_entry(false, name) else {
            return false;
        };
        let (kind, int, text) = match &param {
            GuiArg::None => (sys::BH_GUIP_NONE, 0, ""),
            GuiArg::Int(i) => (sys::BH_GUIP_INT, *i, ""),
            GuiArg::Text(t) => (sys::BH_GUIP_TEXT, 0, t.as_str()),
            GuiArg::Window(t) => (sys::BH_GUIP_WINDOW, 0, t.as_str()),
            GuiArg::Icon(t) => (sys::BH_GUIP_ICON, 0, t.as_str()),
            GuiArg::Unknown(k) => (*k, 0, ""),
        };
        let mut a = sys::bh_gui_action {
            size: size_of::<sys::bh_gui_action>() as u32,
            name: bh_str(&reg_name),
            caller: bh_str(caller),
            param_kind: kind,
            param_int: int,
            param_text: bh_str(text),
        };
        let what = format!("gui action {reg_name}");
        // SAFETY: the plugin registered f with user for actions; the payload and its strings live for
        // the call.
        unsafe { self.call(plugin, GUI_ACTION, &what, f, std::ptr::from_mut(&mut a).cast(), user) };
        true
    }

    /// The game asks the query `name` (matched without regard to case) for a `BH_GUIQ_*` value for the
    /// window `caller`. Returns the answer, or `None` if no plugin's query ran, it didn't answer, or the
    /// host can't use an answer of that type (`BH_GUIQ_OTHER`). A text answer goes through a buffer of
    /// [`Config::gui_text_cap`] bytes.
    pub fn gui_query(&self, name: &str, caller: &str, ty: u32, param: i32) -> Option<GuiAnswer> {
        let (plugin, reg_name, f, user) = self.gui_entry(true, name)?;
        let cap = self.inner.cfg.gui_text_cap;
        let mut buf = vec![0xa5u8; cap as usize];
        let mut q = sys::bh_gui_query {
            size: size_of::<sys::bh_gui_query>() as u32,
            name: bh_str(&reg_name),
            caller: bh_str(caller),
            type_: ty,
            param,
            answered: 0,
            int_value: 0,
            float_value: 0.0,
            text: if cap == 0 {
                std::ptr::null_mut()
            } else {
                buf.as_mut_ptr().cast()
            },
            text_cap: cap,
            text_len: 0,
        };
        let what = format!("gui query {reg_name}");
        // SAFETY: as for call_gui_action; buf has cap writable bytes for the call.
        let code = unsafe { self.call(plugin, GUI_QUERY, &what, f, std::ptr::from_mut(&mut q).cast(), user) };
        if code != 0 || q.answered == 0 {
            return None;
        }
        match ty {
            sys::BH_GUIQ_TEXT => {
                if q.text_len > cap {
                    self.violation(plugin, &format!("a GUI text answer of {} bytes in {cap}", q.text_len));
                }
                let bytes = &buf[..(q.text_len.min(cap) as usize)];
                let text = String::from_utf8(bytes.to_vec()).unwrap_or_else(|_| {
                    self.violation(plugin, "a GUI text answer is not UTF-8");
                    String::from_utf8_lossy(bytes).into_owned()
                });
                Some(GuiAnswer::Text(text))
            }
            sys::BH_GUIQ_POSX..=sys::BH_GUIQ_ANGLE => Some(GuiAnswer::Float(q.float_value)),
            sys::BH_GUIQ_STATE => Some(GuiAnswer::Int(q.int_value)),
            _ => None,
        }
    }

    fn violation(&self, plugin: PluginId, what: &str) {
        let mut st = self.inner.st.borrow_mut();
        let id = st.plugins[plugin].id.clone();
        st.violations.push(format!("{id}: {what}"));
    }

    /// How many GUI actions and queries a plugin has registered.
    pub fn gui_registrations(&self, plugin: PluginId) -> usize {
        self.inner.st.borrow().gui.iter().filter(|g| g.plugin == plugin).count()
    }

    /// A hit, as `GenericDamage` takes it: runs the damage filter chain; unless it is cancelled, takes
    /// the final amount off the victim's health (down to 0) and, if it was more than 0, fires
    /// `BH_EV_DAMAGE_APPLIED`. Returns the payload after the chain.
    pub fn damage(&self, victim: sys::bh_creature, aggressor: sys::bh_creature, amount: i32, ty: u32) -> sys::bh_damage {
        let mut d = sys::bh_damage {
            size: size_of::<sys::bh_damage>() as u32,
            victim,
            aggressor,
            amount,
            type_: ty,
            cancel: 0,
        };
        self.fire_with(sys::BH_FL_DAMAGE, std::ptr::from_mut(&mut d).cast());
        if d.cancel != 0 || d.amount <= 0 {
            return d;
        }
        let (before, after) = {
            let mut st = self.inner.st.borrow_mut();
            let Some(c) = live_mut(&mut st, victim) else { return d };
            let before = c.health;
            c.health = (c.health - d.amount).max(0);
            (before, c.health)
        };
        let mut applied = sys::bh_damage_applied {
            size: size_of::<sys::bh_damage_applied>() as u32,
            victim,
            aggressor,
            amount: d.amount,
            type_: d.type_,
            health_before: before,
            health_after: after,
            killed: (after == 0) as i32,
        };
        self.fire_with(sys::BH_EV_DAMAGE_APPLIED, std::ptr::from_mut(&mut applied).cast());
        d
    }

    /// The pads after the game read them: runs the input filter chain over them and returns its result
    /// (the mock leaves working out the edges to the real host).
    pub fn input(&self, pads: [sys::bh_pad; 2]) -> sys::bh_input {
        let mut i = sys::bh_input {
            size: size_of::<sys::bh_input>() as u32,
            count: 2,
            pads,
        };
        self.fire_with(sys::BH_FL_INPUT, std::ptr::from_mut(&mut i).cast());
        i
    }

    /// Sets a key of a plugin's configuration (`BH_CFG_*` type, value as config_get returns it).
    pub fn set_config(&self, plugin: &str, key: &str, ty: u32, value: &str) {
        let mut st = self.inner.st.borrow_mut();
        st.config.retain(|(p, k, _, _)| !(p == plugin && k == key));
        st.config.push((plugin.to_owned(), key.to_owned(), ty, value.to_owned()));
    }

    /// Makes a creature the player.
    pub fn set_player(&self, h: sys::bh_creature) {
        self.inner.st.borrow_mut().player = h;
    }

    /// A creature's health as the game has it, or `None` if it is gone.
    pub fn creature_health(&self, h: sys::bh_creature) -> Option<i32> {
        live_mut(&mut self.inner.st.borrow_mut(), h).map(|c| c.health)
    }

    /// A handle with a slot and generation, to test stale and out-of-range handles.
    pub fn raw_handle(slot: u32, generation: u32) -> sys::bh_creature {
        slot | generation << sys::BH_HANDLE_SLOT_BITS
    }

    /// Every log line so far: the plugins' and the host's.
    pub fn log_lines(&self) -> Vec<LogLine> {
        self.inner.log.lock().unwrap().clone()
    }

    /// The log as plugins.log would have it.
    pub fn log_text(&self) -> String {
        self.log_lines().iter().map(|l| format!("{l}\n")).collect()
    }

    /// Everything drawn so far.
    pub fn draws(&self) -> Vec<Draw> {
        self.inner.st.borrow().draws.clone()
    }

    /// The text drawn in the last `render_2d` (the current frame).
    pub fn texts(&self) -> Vec<String> {
        let st = self.inner.st.borrow();
        st.draws
            .iter()
            .filter_map(|d| match d {
                Draw::Text { frame, text, .. } if *frame == st.frame_count => Some(text.clone()),
                _ => None,
            })
            .collect()
    }

    /// The `bh.creature` table, for tests that call the ABI directly as a C plugin would.
    pub fn creature_table(&self) -> *const sys::bh_creature_v0 {
        &self.inner.creature
    }

    /// The `bh.level` table, likewise.
    pub fn level_table(&self) -> *const sys::bh_level_v0 {
        &self.inner.level
    }

    /// The `bh.gui` table, likewise.
    pub fn gui_table(&self) -> *const sys::bh_gui_v0 {
        &self.inner.gui
    }

    /// API misuse the host refused (a ctx kept past its callback, a call off the main thread...).
    pub fn violations(&self) -> Vec<String> {
        self.inner.st.borrow().violations.clone()
    }

    /// A plugin's state.
    pub fn state(&self, plugin: PluginId) -> PluginState {
        self.inner.st.borrow().plugins[plugin].state.clone()
    }

    /// Whether a plugin is loaded and enabled.
    pub fn is_enabled(&self, plugin: PluginId) -> bool {
        self.state(plugin) == PluginState::Enabled
    }

    /// How many subscriptions a plugin has.
    pub fn subscriptions(&self, plugin: PluginId) -> usize {
        self.inner
            .st
            .borrow()
            .subs
            .iter()
            .filter(|s| s.plugin == plugin)
            .count()
    }

    /// Calls every enabled plugin's shutdown, in reverse load order. Disabled plugins aren't called.
    pub fn shutdown(&self) {
        let todo: Vec<(
            PluginId,
            *mut sys::bh_host,
            Option<unsafe extern "C" fn(*mut sys::bh_host)>,
        )> = {
            let mut st = self.inner.st.borrow_mut();
            if st.shut_down {
                return;
            }
            st.shut_down = true;
            st.plugins
                .iter()
                .enumerate()
                .rev()
                .filter(|(_, p)| p.state == PluginState::Enabled)
                // SAFETY: desc lives as long as its library, which is never unloaded.
                .map(|(i, p)| {
                    (i, std::ptr::from_ref::<HostObj>(&p.obj).cast_mut().cast(), unsafe {
                        (*p.desc).shutdown
                    })
                })
                .collect()
        };
        for (index, obj, shutdown) in todo {
            if let Some(f) = shutdown {
                // SAFETY: the plugin's init succeeded; obj is its host pointer.
                unsafe { f(obj) };
            }
            let mut st = self.inner.st.borrow_mut();
            st.subs.retain(|s| s.plugin != index);
            st.plugins[index].state = PluginState::Shutdown;
        }
    }
}

impl Drop for Host {
    fn drop(&mut self) {
        self.shutdown();
    }
}

/// The plugin library cargo built for the package whose integration test is running: `lib<name>.so`.
///
/// Give the plugin `crate-type = ["cdylib", "rlib"]`: with `rlib` too, cargo builds the library for the
/// package's integration tests (a `cdylib` alone isn't built for them). It lands next to the test binary
/// (`target/<profile>/deps/`) or, with cargo's newer build-dir layout, in a sibling
/// `target/<profile>/build/<package>/<hash>/out/`; the newest match wins.
pub fn built_library(name: &str) -> std::path::PathBuf {
    let file = format!("{}{name}{}", std::env::consts::DLL_PREFIX, std::env::consts::DLL_SUFFIX);
    let exe = std::env::current_exe().expect("the test binary's path");
    let mut found: Vec<std::path::PathBuf> = Vec::new();
    for dir in exe.ancestors().skip(1).take(4) {
        found.push(dir.join(&file));
        if let Ok(entries) = std::fs::read_dir(dir) {
            found.extend(entries.flatten().map(|e| e.path().join("out").join(&file)));
        }
    }
    found
        .into_iter()
        .filter_map(|p| Some((std::fs::metadata(&p).ok()?.modified().ok()?, p)))
        .max()
        .map(|(_, p)| p)
        .unwrap_or_else(|| panic!("{file} not found near {}", exe.display()))
}

fn event_name(event: u32) -> &'static str {
    match event {
        sys::BH_EV_GAME_READY => "game_ready",
        sys::BH_EV_FRAME => "frame",
        sys::BH_EV_RENDER_2D => "render_2d",
        sys::BH_EV_LEVEL_START => "level_start",
        sys::BH_EV_LEVEL_EXIT => "level_exit",
        sys::BH_EV_CREATURE_SPAWNED => "creature_spawned",
        sys::BH_EV_CREATURE_REMOVED => "creature_removed",
        sys::BH_EV_DAMAGE_APPLIED => "damage_applied",
        sys::BH_FL_DAMAGE => "damage filter",
        sys::BH_FL_INPUT => "input filter",
        sys::BH_FL_SHOOTABLE_DAMAGE => "shootable damage filter",
        _ => "unknown",
    }
}

fn bump(generation: u32) -> u32 {
    match (generation + 1) & GEN_MASK {
        0 => 1,
        g => g,
    }
}

fn slot_of(h: sys::bh_creature) -> usize {
    (h & ((1 << sys::BH_HANDLE_SLOT_BITS) - 1)) as usize
}

/// The live creature a handle names, or `None` if the handle is 0, out of range or stale.
fn live_mut(st: &mut State, h: sys::bh_creature) -> Option<&mut Creature> {
    let slot = st.creatures.get_mut(slot_of(h))?;
    if h == 0 || slot.generation != h >> sys::BH_HANDLE_SLOT_BITS {
        return None;
    }
    slot.live.as_mut()
}

fn handle(st: &State, slot: usize) -> sys::bh_creature {
    slot as u32 | st.creatures[slot].generation << sys::BH_HANDLE_SLOT_BITS
}

/// The live shootable a handle names, as [`live_mut`].
fn shootable_mut(st: &mut State, h: sys::bh_shootable) -> Option<&mut Shootable> {
    let slot = st.shootables.get_mut(slot_of(h))?;
    if h == 0 || slot.generation != h >> sys::BH_HANDLE_SLOT_BITS {
        return None;
    }
    slot.live.as_mut()
}

fn shootable_handle(st: &State, slot: usize) -> sys::bh_shootable {
    slot as u32 | st.shootables[slot].generation << sys::BH_HANDLE_SLOT_BITS
}

/// A `bh_str` borrowing `s`.
fn bh_str(s: &str) -> sys::bh_str {
    sys::bh_str {
        ptr: s.as_ptr().cast(),
        len: s.len() as u32,
    }
}

/// Copies `full` into the caller's `out` as far as both know it: `min(out->size, size_of::<T>())`
/// bytes, keeping the caller's size. `BH_ERR_BAD_ARG` if out is NULL or its size doesn't cover itself.
///
/// # Safety
/// `out` must be NULL or point at a struct of the caller's that starts with its `uint32_t size` and has
/// that many writable bytes.
unsafe fn fill_sized<T: Copy>(out: *mut T, full: &T) -> i32 {
    if out.is_null() {
        return sys::BH_ERR_BAD_ARG;
    }
    // SAFETY: per the contract, out starts with its size.
    let size = unsafe { std::ptr::read(out.cast::<u32>()) } as usize;
    if size < size_of::<u32>() {
        return sys::BH_ERR_BAD_ARG;
    }
    let n = size.min(size_of::<T>());
    // SAFETY: out has size writable bytes; full has size_of::<T>(); n is at most both. The size field
    // (the first 4 bytes) stays the caller's.
    unsafe {
        std::ptr::copy_nonoverlapping(
            std::ptr::from_ref(full).cast::<u8>().add(4),
            out.cast::<u8>().add(4),
            n - 4,
        )
    };
    0
}

/// A `bh.gui` name as the host keeps it: `[a-z0-9_]+` after folding upper case, or `None`.
fn gui_key(name: &str) -> Option<String> {
    (!name.is_empty() && name.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_'))
        .then(|| name.to_ascii_lowercase())
}

// --- The tables' functions ---------------------------------------------------------------------------

/// The host and plugin behind a `bh_host *`.
///
/// # Safety
/// `host` must be NULL or a pointer this host gave to init.
unsafe fn host_of<'a>(host: *mut sys::bh_host) -> Option<(&'a HostInner, PluginId)> {
    if host.is_null() {
        return None;
    }
    // SAFETY: per the contract, host points at a HostObj, which points at its HostInner.
    let obj = unsafe { &*host.cast::<HostObj>() };
    Some((unsafe { &*obj.inner }, obj.index))
}

/// Checks a `bh_ctx *`: live, on the main thread and, if `event` is given, in that event.
///
/// # Safety
/// `ctx` must be NULL or a pointer this host passed to a callback.
unsafe fn ctx_of<'a>(ctx: *mut sys::bh_ctx, event: Option<u32>) -> Result<(&'a HostInner, &'a CtxObj), i32> {
    if ctx.is_null() {
        return Err(sys::BH_ERR_BAD_ARG);
    }
    // SAFETY: per the contract; CtxObjs are kept until the host goes.
    let c = unsafe { &*ctx.cast::<CtxObj>() };
    let inner = unsafe { &*c.inner };
    let problem = if !c.live.get() {
        Some("a bh_ctx was used after its callback returned")
    } else if thread::current().id() != inner.main_thread {
        Some("a bh_ctx was used off the main thread")
    } else if event.is_some_and(|e| e != c.event) {
        Some("bh.render2d was called outside render_2d")
    } else {
        None
    };
    if let Some(p) = problem {
        let mut st = inner.st.borrow_mut();
        let id = st.plugins[c.plugin].id.clone();
        st.violations.push(format!("{id}: {p}"));
        return Err(sys::BH_ERR_CONTEXT);
    }
    Ok((inner, c))
}

/// # Safety
/// `s` must point at `len` readable bytes (or be empty).
unsafe fn read_str(s: sys::bh_str) -> String {
    if s.ptr.is_null() || s.len == 0 {
        return String::new();
    }
    // SAFETY: per the contract.
    String::from_utf8_lossy(unsafe { std::slice::from_raw_parts(s.ptr.cast::<u8>(), s.len as usize) }).into_owned()
}

unsafe extern "C" fn core_log(host: *mut sys::bh_host, level: u32, message: sys::bh_str) {
    // SAFETY: host is ours (bh_core contract).
    let Some((inner, index)) = (unsafe { host_of(host) }) else {
        return;
    };
    // SAFETY: message is a bh_str the plugin owns for the call.
    let text = unsafe { read_str(message) };
    // The plugin's id: plugins only grows, but it is in the RefCell, which only the main thread may touch.
    let plugin = if thread::current().id() == inner.main_thread {
        inner
            .st
            .try_borrow()
            .map(|st| st.plugins[index].id.clone())
            .unwrap_or_else(|_| format!("plugin {index}"))
    } else {
        format!("plugin {index}")
    };
    inner.log.lock().unwrap().push(LogLine { plugin, level, text });
}

unsafe extern "C" fn core_subscribe(
    host: *mut sys::bh_host,
    event: u32,
    order: i32,
    f: sys::bh_event_fn,
    user: *mut c_void,
) -> i32 {
    // SAFETY: host is ours.
    let Some((inner, index)) = (unsafe { host_of(host) }) else {
        return sys::BH_ERR_BAD_ARG;
    };
    let mut st = inner.st.borrow_mut();
    if st.initializing != Some(index) {
        return sys::BH_ERR_CONTEXT;
    }
    if event_name(event) == "unknown"
        || (inner.cfg.abi_minor < 2 && event > sys::BH_EV_RENDER_2D)
        || (inner.cfg.abi_minor < 3 && event == sys::BH_FL_SHOOTABLE_DAMAGE)
    {
        return sys::BH_ERR_UNSUPPORTED;
    }
    let Some(f) = f else { return sys::BH_ERR_BAD_ARG };
    let seq = st.next_seq;
    st.next_seq += 1;
    st.subs.push(Sub {
        plugin: index,
        event,
        order,
        seq,
        f,
        user,
    });
    0
}

unsafe extern "C" fn core_plugin_dir(host: *mut sys::bh_host, out: *mut sys::bh_str) -> i32 {
    // SAFETY: host is ours.
    let Some((inner, index)) = (unsafe { host_of(host) }) else {
        return sys::BH_ERR_BAD_ARG;
    };
    if out.is_null() {
        return sys::BH_ERR_BAD_ARG;
    }
    let st = inner.st.borrow();
    let dir = &st.plugins[index].dir;
    // SAFETY: out is a valid out-pointer; the String's buffer lives until the host goes.
    unsafe {
        *out = sys::bh_str {
            ptr: dir.as_ptr().cast(),
            len: dir.len() as u32,
        }
    };
    0
}

unsafe extern "C" fn core_get_interface(host: *mut sys::bh_host, name: *const c_char, version: u32) -> *const c_void {
    // SAFETY: host is ours.
    let Some((inner, _)) = (unsafe { host_of(host) }) else {
        return std::ptr::null();
    };
    if name.is_null() || version != 0 {
        return std::ptr::null();
    }
    // SAFETY: name is NUL-terminated.
    let name = unsafe { CStr::from_ptr(name) }.to_bytes_with_nul();
    if name == sys::BH_IFACE_GAME {
        std::ptr::from_ref(&inner.game).cast()
    } else if name == sys::BH_IFACE_RENDER2D {
        std::ptr::from_ref(&inner.render2d).cast()
    } else if name == sys::BH_IFACE_CREATURE && inner.cfg.creatures {
        std::ptr::from_ref(&inner.creature).cast()
    } else if name == sys::BH_IFACE_LEVEL && inner.cfg.level {
        std::ptr::from_ref(&inner.level).cast()
    } else if name == sys::BH_IFACE_GUI && inner.cfg.gui {
        std::ptr::from_ref(&inner.gui).cast()
    } else {
        std::ptr::null()
    }
}

unsafe extern "C" fn core_config_get(
    host: *mut sys::bh_host,
    key: sys::bh_str,
    ty: *mut u32,
    value: *mut sys::bh_str,
) -> i32 {
    // SAFETY: host is ours.
    let Some((inner, index)) = (unsafe { host_of(host) }) else {
        return sys::BH_ERR_BAD_ARG;
    };
    // SAFETY: key is the plugin's for the call.
    let key = unsafe { read_str(key) };
    let st = inner.st.borrow();
    let id = &st.plugins[index].id;
    let Some((_, _, t, v)) = st.config.iter().find(|(p, k, _, _)| p == id && *k == key) else {
        return sys::BH_ERR_NOT_FOUND;
    };
    // SAFETY: the out-pointers are valid or NULL; the String's buffer stays until the key is set again.
    unsafe {
        if !ty.is_null() {
            *ty = *t;
        }
        if !value.is_null() {
            *value = sys::bh_str {
                ptr: v.as_ptr().cast(),
                len: v.len() as u32,
            };
        }
    }
    0
}

unsafe extern "C" fn game_frame_count(ctx: *mut sys::bh_ctx) -> u32 {
    // SAFETY: ctx came from this host (bh_game_v0 contract); likewise below.
    match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner.st.borrow().frame_count,
        Err(_) => 0,
    }
}

unsafe extern "C" fn game_frame_time(ctx: *mut sys::bh_ctx) -> f32 {
    match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner.st.borrow().frame_time,
        Err(_) => 0.0,
    }
}

unsafe extern "C" fn game_paused(ctx: *mut sys::bh_ctx) -> i32 {
    match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner.st.borrow().paused as i32,
        Err(_) => 0,
    }
}

unsafe extern "C" fn game_level_name(ctx: *mut sys::bh_ctx, buf: *mut c_char, cap: u32) -> u32 {
    let Ok((inner, _)) = (unsafe { ctx_of(ctx, None) }) else {
        return 0;
    };
    let st = inner.st.borrow();
    let Some(name) = &st.level else { return 0 };
    let n = name.len().min(cap as usize);
    if n > 0 && !buf.is_null() {
        // SAFETY: buf has cap writable bytes.
        unsafe { std::ptr::copy_nonoverlapping(name.as_ptr(), buf.cast::<u8>(), n) };
    }
    name.len() as u32
}

unsafe extern "C" fn r2d_text(ctx: *mut sys::bh_ctx, x: i32, y: i32, rgba: u32, text: sys::bh_str) -> i32 {
    let (inner, c) = match unsafe { ctx_of(ctx, Some(sys::BH_EV_RENDER_2D)) } {
        Ok(v) => v,
        Err(e) => return e,
    };
    // SAFETY: text is the plugin's for the call.
    let text = unsafe { read_str(text) };
    let mut st = inner.st.borrow_mut();
    let (plugin, frame) = (st.plugins[c.plugin].id.clone(), st.frame_count);
    st.draws.push(Draw::Text {
        plugin,
        frame,
        x,
        y,
        rgba,
        text,
    });
    0
}

unsafe extern "C" fn r2d_rect(ctx: *mut sys::bh_ctx, x: i32, y: i32, w: i32, h: i32, rgba: u32) -> i32 {
    let (inner, c) = match unsafe { ctx_of(ctx, Some(sys::BH_EV_RENDER_2D)) } {
        Ok(v) => v,
        Err(e) => return e,
    };
    if w < 0 || h < 0 {
        return sys::BH_ERR_BAD_ARG;
    }
    let mut st = inner.st.borrow_mut();
    let (plugin, frame) = (st.plugins[c.plugin].id.clone(), st.frame_count);
    st.draws.push(Draw::Rect {
        plugin,
        frame,
        rect: (x, y, w, h),
        rgba,
    });
    0
}

unsafe extern "C" fn cr_player(ctx: *mut sys::bh_ctx) -> sys::bh_creature {
    match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner.st.borrow().player,
        Err(_) => 0,
    }
}

unsafe extern "C" fn cr_next(ctx: *mut sys::bh_ctx, prev: sys::bh_creature) -> sys::bh_creature {
    let Ok((inner, _)) = (unsafe { ctx_of(ctx, None) }) else {
        return 0;
    };
    let st = inner.st.borrow();
    let start = if prev == 0 { 0 } else { slot_of(prev) + 1 };
    (start..CREATURE_SLOTS)
        .find(|&s| st.creatures[s].live.is_some())
        .map_or(0, |s| handle(&st, s))
}

unsafe extern "C" fn cr_position(ctx: *mut sys::bh_ctx, c: sys::bh_creature, out: *mut sys::bh_vec3) -> i32 {
    let inner = match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner,
        Err(e) => return e,
    };
    if out.is_null() {
        return sys::BH_ERR_BAD_ARG;
    }
    match live_mut(&mut inner.st.borrow_mut(), c) {
        // SAFETY: out is a valid out-pointer.
        Some(cr) => unsafe { *out = cr.position },
        None => return sys::BH_ERR_STALE,
    }
    0
}

unsafe extern "C" fn cr_health(ctx: *mut sys::bh_ctx, c: sys::bh_creature, out: *mut i32) -> i32 {
    let inner = match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner,
        Err(e) => return e,
    };
    if out.is_null() {
        return sys::BH_ERR_BAD_ARG;
    }
    match live_mut(&mut inner.st.borrow_mut(), c) {
        // SAFETY: out is a valid out-pointer.
        Some(cr) => unsafe { *out = cr.health },
        None => return sys::BH_ERR_STALE,
    }
    0
}

unsafe extern "C" fn cr_max_health(ctx: *mut sys::bh_ctx, c: sys::bh_creature, out: *mut i32) -> i32 {
    let inner = match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner,
        Err(e) => return e,
    };
    if out.is_null() {
        return sys::BH_ERR_BAD_ARG;
    }
    match live_mut(&mut inner.st.borrow_mut(), c) {
        // SAFETY: out is a valid out-pointer.
        Some(cr) => unsafe { *out = cr.max_health },
        None => return sys::BH_ERR_STALE,
    }
    0
}

unsafe extern "C" fn cr_name(ctx: *mut sys::bh_ctx, c: sys::bh_creature, buf: *mut c_char, cap: u32) -> u32 {
    let Ok((inner, _)) = (unsafe { ctx_of(ctx, None) }) else {
        return 0;
    };
    let mut st = inner.st.borrow_mut();
    let Some(cr) = live_mut(&mut st, c) else { return 0 };
    let n = cr.name.len().min(cap as usize);
    if n > 0 && !buf.is_null() {
        // SAFETY: buf has cap writable bytes.
        unsafe { std::ptr::copy_nonoverlapping(cr.name.as_ptr(), buf.cast::<u8>(), n) };
    }
    cr.name.len() as u32
}

unsafe extern "C" fn cr_set_health(ctx: *mut sys::bh_ctx, c: sys::bh_creature, health: i32) -> i32 {
    let inner = match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner,
        Err(e) => return e,
    };
    let mut st = inner.st.borrow_mut();
    if live_mut(&mut st, c).is_none() {
        return sys::BH_ERR_STALE;
    }
    st.deferred.push((c, health));
    0
}

unsafe extern "C" fn lv_find_creature(ctx: *mut sys::bh_ctx, name: sys::bh_str) -> sys::bh_creature {
    let Ok((inner, _)) = (unsafe { ctx_of(ctx, None) }) else {
        return 0;
    };
    // SAFETY: name is the plugin's for the call.
    let name = unsafe { read_str(name) };
    let st = inner.st.borrow();
    (0..CREATURE_SLOTS)
        .find(|&s| {
            st.creatures[s]
                .live
                .as_ref()
                .and_then(|c| c.ai_name.as_ref())
                .is_some_and(|n| n.eq_ignore_ascii_case(&name))
        })
        .map_or(0, |s| handle(&st, s))
}

unsafe extern "C" fn lv_find_shootable(ctx: *mut sys::bh_ctx, name: sys::bh_str) -> sys::bh_shootable {
    let Ok((inner, _)) = (unsafe { ctx_of(ctx, None) }) else {
        return 0;
    };
    // SAFETY: name is the plugin's for the call.
    let name = unsafe { read_str(name) };
    if name.is_empty() {
        return 0;
    }
    let st = inner.st.borrow();
    (0..st.shootables.len())
        .find(|&s| {
            st.shootables[s]
                .live
                .as_ref()
                .is_some_and(|sh| sh.name.eq_ignore_ascii_case(&name))
        })
        .map_or(0, |s| shootable_handle(&st, s))
}

unsafe extern "C" fn lv_next_shootable(ctx: *mut sys::bh_ctx, prev: sys::bh_shootable) -> sys::bh_shootable {
    let Ok((inner, _)) = (unsafe { ctx_of(ctx, None) }) else {
        return 0;
    };
    let st = inner.st.borrow();
    let start = if prev == 0 { 0 } else { slot_of(prev) + 1 };
    (start..st.shootables.len())
        .find(|&s| st.shootables[s].live.is_some())
        .map_or(0, |s| shootable_handle(&st, s))
}

unsafe extern "C" fn lv_shootable_name(ctx: *mut sys::bh_ctx, s: sys::bh_shootable, buf: *mut c_char, cap: u32) -> u32 {
    let Ok((inner, _)) = (unsafe { ctx_of(ctx, None) }) else {
        return 0;
    };
    let mut st = inner.st.borrow_mut();
    let Some(sh) = shootable_mut(&mut st, s) else { return 0 };
    let n = sh.name.len().min(cap as usize);
    if n > 0 && !buf.is_null() {
        // SAFETY: buf has cap writable bytes.
        unsafe { std::ptr::copy_nonoverlapping(sh.name.as_ptr(), buf.cast::<u8>(), n) };
    }
    sh.name.len() as u32
}

unsafe extern "C" fn lv_shootable_position(ctx: *mut sys::bh_ctx, s: sys::bh_shootable, out: *mut sys::bh_vec3) -> i32 {
    let inner = match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner,
        Err(e) => return e,
    };
    if out.is_null() {
        return sys::BH_ERR_BAD_ARG;
    }
    match shootable_mut(&mut inner.st.borrow_mut(), s) {
        // SAFETY: out is a valid out-pointer.
        Some(sh) => unsafe { *out = sh.position },
        None => return sys::BH_ERR_STALE,
    }
    0
}

unsafe extern "C" fn lv_shootable_state(
    ctx: *mut sys::bh_ctx,
    s: sys::bh_shootable,
    out: *mut sys::bh_shootable_state,
) -> i32 {
    let inner = match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner,
        Err(e) => return e,
    };
    let full = match shootable_mut(&mut inner.st.borrow_mut(), s) {
        Some(sh) => sys::bh_shootable_state {
            size: size_of::<sys::bh_shootable_state>() as u32,
            hits: sh.hits,
            active: sh.active as i32,
            triggered: sh.triggered as i32,
            room: sh.room,
        },
        None => return sys::BH_ERR_STALE,
    };
    // SAFETY: out is the caller's sized struct (bh_level_v0.shootable_state).
    unsafe { fill_sized(out, &full) }
}

unsafe extern "C" fn lv_puzzle_state(ctx: *mut sys::bh_ctx, name: sys::bh_str, out: *mut sys::bh_puzzle_state) -> i32 {
    let inner = match unsafe { ctx_of(ctx, None) } {
        Ok((inner, _)) => inner,
        Err(e) => return e,
    };
    // SAFETY: name is the plugin's for the call.
    let name = unsafe { read_str(name) };
    let full = {
        let st = inner.st.borrow();
        match st.puzzles.iter().find(|(n, _)| n.eq_ignore_ascii_case(&name)) {
            Some((_, p)) => *p,
            None => return sys::BH_ERR_NOT_FOUND,
        }
    };
    // SAFETY: out is the caller's sized struct (bh_level_v0.puzzle_state).
    unsafe { fill_sized(out, &full) }
}

/// bh.gui's register_action and register_query.
///
/// # Safety
/// `host` must be NULL or one this host gave to init; `name` the plugin's for the call.
unsafe fn gui_register(
    host: *mut sys::bh_host,
    query: bool,
    name: sys::bh_str,
    f: sys::bh_event_fn,
    user: *mut c_void,
) -> i32 {
    // SAFETY: per the contract.
    let Some((inner, index)) = (unsafe { host_of(host) }) else {
        return sys::BH_ERR_BAD_ARG;
    };
    let mut st = inner.st.borrow_mut();
    if st.initializing != Some(index) {
        return sys::BH_ERR_CONTEXT;
    }
    // SAFETY: per the contract.
    let name = unsafe { read_str(name) };
    let (Some(key), Some(f)) = (gui_key(&name), f) else {
        return sys::BH_ERR_BAD_ARG;
    };
    let same = |g: &&GuiEntry| g.query == query && g.key == key;
    if st.gui.iter().filter(same).any(|g| g.plugin == index) {
        return sys::BH_ERR_BAD_ARG;
    }
    if st.gui.iter().filter(|g| g.query == query).count() >= GUI_LIMIT {
        return sys::BH_ERR_UNSUPPORTED;
    }
    let kind = if query { "query" } else { "action" };
    if let Some(earlier) = st.gui.iter().find(same) {
        let text = format!(
            "gui {kind} {key}: {} has it, not {}",
            st.plugins[index].id, st.plugins[earlier.plugin].id
        );
        inner.log.lock().unwrap().push(LogLine {
            plugin: "host".into(),
            level: sys::BH_LOG_WARN,
            text,
        });
    }
    st.gui.push(GuiEntry {
        plugin: index,
        query,
        key,
        f,
        user,
    });
    0
}

unsafe extern "C" fn gui_register_action(
    host: *mut sys::bh_host,
    name: sys::bh_str,
    f: sys::bh_event_fn,
    user: *mut c_void,
) -> i32 {
    // SAFETY: bh_gui_v0 contract.
    unsafe { gui_register(host, false, name, f, user) }
}

unsafe extern "C" fn gui_register_query(
    host: *mut sys::bh_host,
    name: sys::bh_str,
    f: sys::bh_event_fn,
    user: *mut c_void,
) -> i32 {
    // SAFETY: bh_gui_v0 contract.
    unsafe { gui_register(host, true, name, f, user) }
}
