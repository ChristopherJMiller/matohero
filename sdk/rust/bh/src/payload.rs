//! The payloads of the events, filters and GUI callbacks (ABI 0.2 and 0.3), and the plugin's
//! configuration.

use core::marker::PhantomData;
use std::borrow::Cow;

use crate::__rt::{Tables, field};
use crate::{CreatureId, ShootableId, sys};

/// A hit, as the damage filter sees it before the game applies it (`bh_damage`). Change it with the
/// setters: each subscriber sees the one before's changes, and the game acts on the last.
///
/// `amount` is before the game's multipliers (elements, sub-targets and, for the player, the Toa's
/// strength) and its invulnerability check.
pub struct Damage<'p> {
    raw: &'p mut sys::bh_damage,
}

impl<'p> Damage<'p> {
    pub(crate) fn new(raw: &'p mut sys::bh_damage) -> Damage<'p> {
        Damage { raw }
    }

    /// Who is hit. `None` only for a creature the host doesn't know (none so far).
    pub fn victim(&self) -> Option<CreatureId> {
        CreatureId::from_raw(self.raw.victim)
    }

    /// The creature behind the hit; `None` if there is none, or it isn't a creature (a trap, a shootable).
    pub fn aggressor(&self) -> Option<CreatureId> {
        CreatureId::from_raw(self.raw.aggressor)
    }

    /// The damage.
    pub fn amount(&self) -> i32 {
        self.raw.amount
    }

    /// Sets the damage.
    pub fn set_amount(&mut self, amount: i32) {
        self.raw.amount = amount;
    }

    /// The game's damage-type bits (`bh::sys::BH_DMG_*`).
    pub fn damage_type(&self) -> u32 {
        self.raw.type_
    }

    /// Sets the damage-type bits.
    pub fn set_damage_type(&mut self, bits: u32) {
        self.raw.type_ = bits;
    }

    /// Whether an earlier subscriber (or this one) cancelled the hit.
    pub fn is_cancelled(&self) -> bool {
        self.raw.cancel != 0
    }

    /// Cancels the hit (or, with `false`, un-cancels it): if it is cancelled after the last subscriber,
    /// the game skips it entirely.
    pub fn set_cancelled(&mut self, cancel: bool) {
        self.raw.cancel = cancel as i32;
    }
}

/// A hit on a shootable, as the shootable damage filter sees it before the game applies it
/// (`bh_shootable_damage`), before the game checks the shootable's vulnerabilities. Change it with the
/// setters, as [`Damage`].
pub struct ShootableDamage<'p> {
    raw: &'p mut sys::bh_shootable_damage,
}

impl<'p> ShootableDamage<'p> {
    pub(crate) fn new(raw: &'p mut sys::bh_shootable_damage) -> ShootableDamage<'p> {
        ShootableDamage { raw }
    }

    /// What is hit. `None` only for a shootable the host doesn't know (none so far).
    pub fn shootable(&self) -> Option<ShootableId> {
        ShootableId::from_raw(self.raw.shootable)
    }

    /// The creature behind the hit; `None` if there is none, or it isn't a creature.
    pub fn aggressor(&self) -> Option<CreatureId> {
        CreatureId::from_raw(self.raw.aggressor)
    }

    /// The damage.
    pub fn amount(&self) -> i32 {
        self.raw.amount
    }

    /// Sets the damage.
    pub fn set_amount(&mut self, amount: i32) {
        self.raw.amount = amount;
    }

    /// The damage-type bits (`bh::sys::BH_DMG_*`).
    pub fn damage_type(&self) -> u32 {
        self.raw.type_
    }

    /// Sets the damage-type bits.
    pub fn set_damage_type(&mut self, bits: u32) {
        self.raw.type_ = bits;
    }

    /// Whether an earlier subscriber (or this one) cancelled the hit.
    pub fn is_cancelled(&self) -> bool {
        self.raw.cancel != 0
    }

    /// Cancels the hit (or, with `false`, un-cancels it): if it is cancelled after the last subscriber,
    /// the game ignores it.
    pub fn set_cancelled(&mut self, cancel: bool) {
        self.raw.cancel = cancel as i32;
    }
}

/// A hit that got through (`bh_damage_applied`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DamageApplied {
    /// Who was hit.
    pub victim: CreatureId,
    /// The creature behind the hit, if it was one.
    pub aggressor: Option<CreatureId>,
    /// The damage after the game's multipliers; for the player, before the Toa's strength.
    pub amount: i32,
    /// The damage-type bits.
    pub damage_type: u32,
    /// The victim's health before the hit.
    pub health_before: i32,
    /// Its health after the hit.
    pub health_after: i32,
    /// Whether the hit killed it.
    pub killed: bool,
}

impl DamageApplied {
    pub(crate) fn from_raw(d: &sys::bh_damage_applied) -> Option<DamageApplied> {
        Some(DamageApplied {
            victim: CreatureId::from_raw(d.victim)?,
            aggressor: CreatureId::from_raw(d.aggressor),
            amount: d.amount,
            damage_type: d.type_,
            health_before: d.health_before,
            health_after: d.health_after,
            killed: d.killed != 0,
        })
    }
}

/// Pad buttons: the PS2's bits, whatever the device (the PC's input runtime maps keys and pads onto them).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub struct Buttons(pub u32);

#[allow(missing_docs)]
impl Buttons {
    pub const NONE: Buttons = Buttons(0);
    pub const L2: Buttons = Buttons(sys::BH_PAD_L2);
    pub const R2: Buttons = Buttons(sys::BH_PAD_R2);
    pub const L1: Buttons = Buttons(sys::BH_PAD_L1);
    pub const R1: Buttons = Buttons(sys::BH_PAD_R1);
    pub const TRIANGLE: Buttons = Buttons(sys::BH_PAD_TRIANGLE);
    pub const CIRCLE: Buttons = Buttons(sys::BH_PAD_CIRCLE);
    pub const CROSS: Buttons = Buttons(sys::BH_PAD_CROSS);
    pub const SQUARE: Buttons = Buttons(sys::BH_PAD_SQUARE);
    pub const SELECT: Buttons = Buttons(sys::BH_PAD_SELECT);
    pub const L3: Buttons = Buttons(sys::BH_PAD_L3);
    pub const R3: Buttons = Buttons(sys::BH_PAD_R3);
    pub const START: Buttons = Buttons(sys::BH_PAD_START);
    pub const UP: Buttons = Buttons(sys::BH_PAD_UP);
    pub const RIGHT: Buttons = Buttons(sys::BH_PAD_RIGHT);
    pub const DOWN: Buttons = Buttons(sys::BH_PAD_DOWN);
    pub const LEFT: Buttons = Buttons(sys::BH_PAD_LEFT);

    /// Whether every bit of `b` is set.
    pub fn contains(self, b: Buttons) -> bool {
        self.0 & b.0 == b.0
    }
}

impl core::ops::BitOr for Buttons {
    type Output = Buttons;
    fn bitor(self, b: Buttons) -> Buttons {
        Buttons(self.0 | b.0)
    }
}

impl core::ops::BitAnd for Buttons {
    type Output = Buttons;
    fn bitand(self, b: Buttons) -> Buttons {
        Buttons(self.0 & b.0)
    }
}

impl core::ops::Not for Buttons {
    type Output = Buttons;
    fn not(self) -> Buttons {
        Buttons(!self.0)
    }
}

/// The pads, as the input filter sees them after the game reads them (`bh_input`).
///
/// If a subscriber changes a pad's buttons, the host works out what was pressed and released from them
/// (unless the subscriber set those too). The mouse's look and aim don't pass through here.
pub struct Input<'p> {
    raw: &'p mut sys::bh_input,
}

impl<'p> Input<'p> {
    pub(crate) fn new(raw: &'p mut sys::bh_input) -> Input<'p> {
        Input { raw }
    }

    /// How many pads there are (2).
    pub fn len(&self) -> usize {
        (self.raw.count as usize).min(self.raw.pads.len())
    }

    /// Whether there are none.
    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    /// Pad `i` (0 is player 1's).
    pub fn pad(&mut self, i: usize) -> Option<Pad<'_>> {
        if i >= self.len() {
            return None;
        }
        Some(Pad {
            raw: &mut self.raw.pads[i],
        })
    }
}

/// One pad of [`Input`].
pub struct Pad<'p> {
    raw: &'p mut sys::bh_pad,
}

impl Pad<'_> {
    /// Whether a pad is there.
    pub fn valid(&self) -> bool {
        self.raw.valid != 0
    }

    /// The buttons held.
    pub fn buttons(&self) -> Buttons {
        Buttons(self.raw.buttons)
    }

    /// Sets the buttons held.
    pub fn set_buttons(&mut self, b: Buttons) {
        self.raw.buttons = b.0;
    }

    /// The buttons that went down this frame.
    pub fn pressed(&self) -> Buttons {
        Buttons(self.raw.pressed)
    }

    /// Sets the buttons that went down this frame.
    pub fn set_pressed(&mut self, b: Buttons) {
        self.raw.pressed = b.0;
    }

    /// The buttons that went up this frame.
    pub fn released(&self) -> Buttons {
        Buttons(self.raw.released)
    }

    /// Sets the buttons that went up this frame.
    pub fn set_released(&mut self, b: Buttons) {
        self.raw.released = b.0;
    }

    /// The left stick, `(x, y)`, 0-255 with 128 the centre; y down.
    pub fn left_stick(&self) -> (u8, u8) {
        (self.raw.lx, self.raw.ly)
    }

    /// Sets the left stick.
    pub fn set_left_stick(&mut self, x: u8, y: u8) {
        self.raw.lx = x;
        self.raw.ly = y;
    }

    /// The right stick, as [`left_stick`](Pad::left_stick).
    pub fn right_stick(&self) -> (u8, u8) {
        (self.raw.rx, self.raw.ry)
    }

    /// Sets the right stick.
    pub fn set_right_stick(&mut self, x: u8, y: u8) {
        self.raw.rx = x;
        self.raw.ry = y;
    }
}

/// A GUI action's call (`bh_gui_action`), from [`Registrar::on_gui_action`](crate::Registrar::on_gui_action):
/// a `.gui` script named the action and the game called it. Its strings live for the call.
pub struct GuiAction<'p> {
    raw: &'p sys::bh_gui_action,
}

impl<'p> GuiAction<'p> {
    pub(crate) fn new(raw: &'p sys::bh_gui_action) -> GuiAction<'p> {
        GuiAction { raw }
    }

    /// The action's name, as registered.
    pub fn name(&self) -> Cow<'p, str> {
        crate::host_str(self.raw.name)
    }

    /// The calling window's name; empty if it has none.
    pub fn caller(&self) -> Cow<'p, str> {
        crate::host_str(self.raw.caller)
    }

    /// The parameter the script gave the action. An unknown kind (from a newer host) is
    /// [`GuiParam::None`].
    pub fn param(&self) -> GuiParam<'p> {
        let text = || crate::host_str(self.raw.param_text);
        match self.raw.param_kind {
            sys::BH_GUIP_INT => GuiParam::Int(self.raw.param_int),
            sys::BH_GUIP_TEXT => GuiParam::Text(text()),
            sys::BH_GUIP_WINDOW => GuiParam::Window(text()),
            sys::BH_GUIP_ICON => GuiParam::Icon(text()),
            _ => GuiParam::None,
        }
    }
}

/// A GUI action's parameter (`BH_GUIP_*`), from [`GuiAction::param`].
#[derive(Clone, Debug, PartialEq, Eq, Hash)]
pub enum GuiParam<'a> {
    /// No parameter.
    None,
    /// A number.
    Int(i32),
    /// A word that names no window or icon (a button's `Action` only).
    Text(Cow<'a, str>),
    /// A window of the GUI, by name.
    Window(Cow<'a, str>),
    /// An icon of the GUI, by name.
    Icon(Cow<'a, str>),
}

/// What a GUI query is asked for (`BH_GUIQ_*`, the game's `QUERYTYPE`): the line of the script that
/// names it (`Text ? name`, `State ? name`...).
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum GuiQueryKind {
    /// A text: answer with [`GuiQuery::set_text`].
    Text,
    /// An x position, in the GUI's 640x480 units: [`GuiQuery::set_float`].
    PosX,
    /// A y position: [`GuiQuery::set_float`].
    PosY,
    /// A width: [`GuiQuery::set_float`].
    Width,
    /// A height: [`GuiQuery::set_float`].
    Height,
    /// A depth: [`GuiQuery::set_float`].
    Z,
    /// An alpha: [`GuiQuery::set_float`].
    Alpha,
    /// An angle: [`GuiQuery::set_float`].
    Angle,
    /// Enabled (or selected) or not: [`GuiQuery::set_state`].
    State,
    /// A use the host can't answer (`BH_GUIQ_OTHER`: a list's, an icon's, a style's), or a kind this SDK
    /// doesn't know.
    Other(u32),
}

impl GuiQueryKind {
    fn from_raw(raw: u32) -> GuiQueryKind {
        match raw {
            sys::BH_GUIQ_TEXT => GuiQueryKind::Text,
            sys::BH_GUIQ_POSX => GuiQueryKind::PosX,
            sys::BH_GUIQ_POSY => GuiQueryKind::PosY,
            sys::BH_GUIQ_WIDTH => GuiQueryKind::Width,
            sys::BH_GUIQ_HEIGHT => GuiQueryKind::Height,
            sys::BH_GUIQ_Z => GuiQueryKind::Z,
            sys::BH_GUIQ_ALPHA => GuiQueryKind::Alpha,
            sys::BH_GUIQ_ANGLE => GuiQueryKind::Angle,
            sys::BH_GUIQ_STATE => GuiQueryKind::State,
            other => GuiQueryKind::Other(other),
        }
    }
}

/// A GUI query's call (`bh_gui_query`), from [`Registrar::on_gui_query`](crate::Registrar::on_gui_query):
/// the game asks for a value. Answer with the setter for its [`kind`](GuiQuery::kind); without an answer
/// the window keeps what it had. Its strings live for the call.
pub struct GuiQuery<'p> {
    raw: &'p mut sys::bh_gui_query,
}

impl<'p> GuiQuery<'p> {
    pub(crate) fn new(raw: &'p mut sys::bh_gui_query) -> GuiQuery<'p> {
        GuiQuery { raw }
    }

    /// The query's name, as registered.
    pub fn name(&self) -> Cow<'p, str> {
        // The name and the caller are the host's strings, apart from the payload and its answer buffer,
        // so they may outlive the borrow of self (not the call).
        crate::host_str(self.raw.name)
    }

    /// The window that asks; empty if it has none.
    pub fn caller(&self) -> Cow<'p, str> {
        crate::host_str(self.raw.caller)
    }

    /// What is asked for.
    pub fn kind(&self) -> GuiQueryKind {
        GuiQueryKind::from_raw(self.raw.type_)
    }

    /// The number after the query's name in the script, or 0.
    pub fn param(&self) -> i32 {
        self.raw.param
    }

    /// Whether this callback has answered (through a setter).
    pub fn answered(&self) -> bool {
        self.raw.answered != 0
    }

    /// Answers a [`GuiQueryKind::Text`] query with `text`. The host's buffer is limited: longer text is cut
    /// at the last whole character that fits.
    pub fn set_text(&mut self, text: &str) {
        let mut n = text.len().min(self.raw.text_cap as usize);
        while !text.is_char_boundary(n) {
            n -= 1;
        }
        if self.raw.text.is_null() {
            n = 0;
        } else if n > 0 {
            // SAFETY: the host's buffer has text_cap writable bytes for the call, and n <= text_cap. A copy
            // that allows overlap, in case text is one of the host's own strings.
            unsafe { core::ptr::copy(text.as_ptr(), self.raw.text.cast::<u8>(), n) };
        }
        self.raw.text_len = n as u32;
        self.raw.answered = 1;
    }

    /// Answers with a number (the payload's `int_value`).
    pub fn set_int(&mut self, value: i32) {
        self.raw.int_value = value;
        self.raw.answered = 1;
    }

    /// Answers a position, size, depth, alpha or angle query, in the GUI's units (640x480).
    pub fn set_float(&mut self, value: f32) {
        self.raw.float_value = value;
        self.raw.answered = 1;
    }

    /// Answers a [`GuiQueryKind::State`] query: enabled (or selected), or disabled.
    pub fn set_state(&mut self, enabled: bool) {
        self.set_int(enabled as i32);
    }
}

/// A configuration value, typed as the file wrote it.
#[derive(Clone, Debug, PartialEq)]
pub enum ConfigValue {
    /// `"text"`
    Str(String),
    /// `42`
    Int(i64),
    /// `1.5`
    Float(f64),
    /// `true`
    Bool(bool),
}

/// The plugin's configuration (`bh_core.config_get`): the keys of its folder's `config.toml`, with the
/// user's `plugin-config/<id>.toml` (next to `plugins.log`) on top. Keys in a `[table]` are dotted
/// (`"display.colour"`).
#[derive(Clone, Copy)]
pub struct Config<'a> {
    t: &'a Tables,
    _not_send: PhantomData<*mut ()>,
}

impl<'a> Config<'a> {
    pub(crate) fn new(t: &'a Tables) -> Config<'a> {
        Config {
            t,
            _not_send: PhantomData,
        }
    }

    /// A key's value, or `None` if no file sets it (or the host has no configuration, before ABI 0.2).
    pub fn get(&self, key: &str) -> Option<ConfigValue> {
        let f = field!(self.t.core, sys::bh_core, config_get)?;
        let mut ty = 0u32;
        let mut out = sys::bh_str {
            ptr: core::ptr::null(),
            len: 0,
        };
        // SAFETY: host and core are init's; the out-pointers are valid; the value lives until shutdown
        // and is copied before this returns.
        if unsafe { f(self.t.host, crate::to_bh_str(key), &mut ty, &mut out) } != 0 {
            return None;
        }
        let text = crate::host_str(out).into_owned();
        Some(match ty {
            sys::BH_CFG_INTEGER => ConfigValue::Int(text.parse().ok()?),
            sys::BH_CFG_FLOAT => ConfigValue::Float(text.parse().ok()?),
            sys::BH_CFG_BOOLEAN => ConfigValue::Bool(text == "true"),
            _ => ConfigValue::Str(text),
        })
    }

    /// A string key.
    pub fn str(&self, key: &str) -> Option<String> {
        match self.get(key)? {
            ConfigValue::Str(s) => Some(s),
            _ => None,
        }
    }

    /// An integer key.
    pub fn int(&self, key: &str) -> Option<i64> {
        match self.get(key)? {
            ConfigValue::Int(i) => Some(i),
            _ => None,
        }
    }

    /// A number: an integer or a float key.
    pub fn float(&self, key: &str) -> Option<f64> {
        match self.get(key)? {
            ConfigValue::Int(i) => Some(i as f64),
            ConfigValue::Float(f) => Some(f),
            _ => None,
        }
    }

    /// A boolean key.
    pub fn bool(&self, key: &str) -> Option<bool> {
        match self.get(key)? {
            ConfigValue::Bool(b) => Some(b),
            _ => None,
        }
    }
}
