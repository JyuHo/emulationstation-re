//! The dialog that remaps the inputs of a controller: its rows, the capture of the next button or axis, and the
//! choice of the hotkey when the dialog is confirmed.

use crate::inputs::{Input as RawInput, Kind};

/// How long a skippable row is held to leave it undefined, in milliseconds.
pub const HOLD_TO_SKIP_MS: i32 = 1000;

pub const COLOR_PRESS: u32 = 0x656565FF;
pub const COLOR_NOT_DEFINED: u32 = 0x999999FF;
pub const COLOR_ASSIGNED: u32 = 0x777777FF;
pub const COLOR_ERROR: u32 = 0x656565FF;

pub const TYPE_AXIS: i32 = Kind::Axis as i32;
pub const TYPE_BUTTON: i32 = Kind::Button as i32;
pub const TYPE_HAT: i32 = Kind::Hat as i32;
pub const TYPE_KEY: i32 = 3;
pub const TYPE_CEC_BUTTON: i32 = 4;
pub const TYPE_COUNT: i32 = 5;

const DEVICE_KEYBOARD: i32 = -1;
const DEVICE_CEC: i32 = -2;

/// The size of the dialog: the whole screen, or 60 % by 75 % of it.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct DialogSize {
    pub width: f32,
    pub height: f32,
}

pub fn dialog_size(full_screen: bool, screen_width: i32, screen_height: i32) -> DialogSize {
    let (width, height) = (screen_width as f32, screen_height as f32);
    if full_screen {
        DialogSize { width, height }
    } else {
        DialogSize {
            width: width * 0.6,
            height: height * 0.75,
        }
    }
}

/// The heights of the rows of the dialog that depend on its size.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct DialogRows {
    pub title: f32,
    pub subtitle1: f32,
    pub subtitle2: f32,
    pub list: f32,
    pub buttons: f32,
}

/// The rows of the dialog. `height` is the one of the dialog, `row_height` the one of a row of the list.
/// A height of 0 is undefined in C++ and is guarded by the casts of Rust.
pub fn dialog_rows(
    title: f32,
    subtitle1: f32,
    subtitle2: f32,
    buttons: f32,
    height: f32,
    row_height: f32,
) -> DialogRows {
    let h = (title + subtitle1 + subtitle2 + 0.03 + buttons) / height;
    let count = ((1.0 - f64::from(h)) / f64::from(row_height / height)) as i32;
    DialogRows {
        title,
        subtitle1,
        subtitle2,
        list: row_height * count as f32 + 2.0,
        buttons,
    }
}

/// The device whose inputs are configured.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub struct Device {
    pub id: i32,
    pub buttons: i32,
    pub axes: i32,
    pub hats: i32,
}

/// One row of the list. The name is the key of the mapping, the display name is translated with "joystick".
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Row {
    pub name: &'static str,
    pub display: &'static str,
    pub icon: &'static str,
    pub skippable: bool,
}

const ROWS: [(&str, bool, &str, &str); 21] = [
    ("b", false, "SOUTH", ":/help/buttons_south.svg"),
    ("a", false, "EAST", ":/help/buttons_east.svg"),
    ("x", true, "NORTH", ":/help/buttons_north.svg"),
    ("y", true, "WEST", ":/help/buttons_west.svg"),
    ("start", true, "START", ":/help/button_start.svg"),
    ("select", true, "SELECT", ":/help/button_select.svg"),
    ("up", false, "D-PAD UP", ":/help/dpad_up.svg"),
    ("down", false, "D-PAD DOWN", ":/help/dpad_down.svg"),
    ("left", false, "D-PAD LEFT", ":/help/dpad_left.svg"),
    ("right", false, "D-PAD RIGHT", ":/help/dpad_right.svg"),
    ("pageup", true, "LEFT SHOULDER", ":/help/button_l.svg"),
    ("pagedown", true, "RIGHT SHOULDER", ":/help/button_r.svg"),
    (
        "joystick1up",
        true,
        "LEFT ANALOG UP",
        ":/help/analog_up.svg",
    ),
    (
        "joystick1left",
        true,
        "LEFT ANALOG LEFT",
        ":/help/analog_left.svg",
    ),
    (
        "joystick2up",
        true,
        "RIGHT ANALOG UP",
        ":/help/analog_up.svg",
    ),
    (
        "joystick2left",
        true,
        "RIGHT ANALOG LEFT",
        ":/help/analog_left.svg",
    ),
    ("l2", true, "LEFT TRIGGER", ":/help/button_lt.svg"),
    ("r2", true, "RIGHT TRIGGER", ":/help/button_rt.svg"),
    ("l3", true, "LEFT STICK PRESS", ":/help/analog_thumb.svg"),
    ("r3", true, "RIGHT STICK PRESS", ":/help/analog_thumb.svg"),
    ("hotkey", false, "HOTKEY", ":/help/button_hotkey.svg"),
];

/// The rows of the dialog, with the skippable ones according to the device.
/// `inverted`: the build with `INVERTEDINPUTCONFIG`, which swaps the names of the south and east buttons.
pub fn rows(device: Device, inverted: bool) -> Vec<Row> {
    let mut rows: Vec<Row> = ROWS
        .iter()
        .map(|&(name, skippable, display, icon)| Row {
            name,
            display,
            icon,
            skippable,
        })
        .collect();

    if inverted {
        rows[0].name = "a";
        rows[1].name = "b";
    }

    if device.id >= 0 {
        rows[1].skippable =
            (device.buttons <= 1) || (device.buttons == 5 && device.axes == 0 && device.hats == 0);
        let no_hats = device.hats == 0;
        rows[6].skippable = no_hats;
        rows[7].skippable = no_hats;
        rows[8].skippable = no_hats;
        rows[9].skippable = no_hats;
    }

    rows
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DeviceTitle {
    Keyboard,
    Cec,
    /// Its number, from 1.
    Gamepad(i32),
}

pub fn device_title(device_id: i32) -> DeviceTitle {
    match device_id {
        DEVICE_KEYBOARD => DeviceTitle::Keyboard,
        DEVICE_CEC => DeviceTitle::Cec,
        id => DeviceTitle::Gamepad(id + 1),
    }
}

/// An input of a device. The default is the one of the C++ `Input` constructor.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Input {
    pub device: i32,
    pub kind: i32,
    pub id: i32,
    pub value: i32,
    pub configured: bool,
}

impl Default for Input {
    fn default() -> Self {
        Self {
            device: DEVICE_KEYBOARD,
            kind: TYPE_COUNT,
            id: -1,
            value: -999,
            configured: false,
        }
    }
}

impl Input {
    pub fn new(device: i32, kind: i32, id: i32, value: i32, configured: bool) -> Self {
        Self {
            device,
            kind,
            id,
            value,
            configured,
        }
    }
}

/// What a row shows.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum State {
    NotDefined,
    Press,
    Assigned(Input),
    AlreadyTaken,
    /// The remaining time of the hold to skip, in seconds.
    HoldToSkip(i32),
}

/// What a state asks the caller to say.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Wording {
    Press,
    NotDefined,
    AlreadyTaken,
    Assigned(Input),
    HoldFor(i32),
}

impl State {
    pub fn wording(self) -> Wording {
        match self {
            Self::NotDefined => Wording::NotDefined,
            Self::Press => Wording::Press,
            Self::Assigned(input) => Wording::Assigned(input),
            Self::AlreadyTaken => Wording::AlreadyTaken,
            Self::HoldToSkip(seconds) => Wording::HoldFor(seconds),
        }
    }
}

pub fn color(state: State, theme_color: u32) -> u32 {
    match state {
        State::NotDefined => COLOR_NOT_DEFINED,
        State::Press => COLOR_PRESS,
        State::Assigned(_) => COLOR_ASSIGNED,
        State::AlreadyTaken => COLOR_ERROR,
        State::HoldToSkip(_) => theme_color,
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Change {
    pub row: usize,
    pub state: State,
    pub color: u32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Assigned {
    pub row: usize,
    pub input: Input,
}

#[derive(Clone, Debug, PartialEq, Eq, Default)]
pub struct InputResult {
    pub handled: bool,
    pub stop_scrolling: bool,
    pub changes: Vec<Change>,
    pub move_grid_cursor: bool,
    pub assigned: Option<Assigned>,
}

#[derive(Clone, Debug, PartialEq, Eq, Default)]
pub struct UpdateResult {
    pub changes: Vec<Change>,
    pub move_grid_cursor: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub struct Status {
    pub configuring_row: bool,
    pub configuring_all: bool,
    pub holding_input: bool,
    pub held_input: Input,
    pub held_time: i32,
    pub held_input_id: usize,
    pub all_inputs_count: usize,
}

/// What the dialog needs of the `InputConfig` of the device.
pub trait Host {
    fn mapped_any(&mut self, input: Input) -> bool;
    fn is_mapped_to(&mut self, name: &[u8], input: Input) -> bool;
    fn map_input(&mut self, name: &[u8], input: Input);
    fn unmap_input(&mut self, name: &[u8]);
    fn get_input(&mut self, name: &[u8], input: &mut Input) -> bool;
    fn clear(&mut self);
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum OkResult {
    Save,
    AskForHotkey,
}

/// The hook for input quirks of some pads in the C++ code. Nothing is filtered today.
pub fn filter_trigger(_input: Input) -> bool {
    false
}

/// The row a move to the next one of the list reaches, or none at the bottom.
pub type MoveNext<'a> = &'a mut dyn FnMut() -> Option<usize>;

/// The dialog. The widgets and the mappings of C++ stay where they are; this keeps what is captured and shown.
pub struct Dialog {
    rows: Vec<Row>,
    ok_button: Vec<u8>,
    configuring_row: bool,
    configuring_all: bool,
    holding_input: bool,
    held_input: Input,
    all_inputs: Vec<Input>,
    held_time: i32,
    held_input_id: usize,
    states: Vec<State>,
}

impl Dialog {
    pub fn new(
        rows: Vec<Row>,
        ok_button: &[u8],
        reconfigure_all: bool,
        host: &mut impl Host,
    ) -> Self {
        if reconfigure_all {
            host.clear();
        }
        let mut dialog = Self {
            states: vec![State::NotDefined; rows.len()],
            rows,
            ok_button: ok_button.to_vec(),
            configuring_row: reconfigure_all,
            configuring_all: reconfigure_all,
            holding_input: false,
            held_input: Input::default(),
            all_inputs: Vec::new(),
            held_time: 0,
            held_input_id: 0,
        };
        if reconfigure_all && !dialog.states.is_empty() {
            dialog.states[0] = State::Press;
        }
        dialog
    }

    pub fn rows(&self) -> &[Row] {
        &self.rows
    }

    pub fn status(&self) -> Status {
        Status {
            configuring_row: self.configuring_row,
            configuring_all: self.configuring_all,
            holding_input: self.holding_input,
            held_input: self.held_input,
            held_time: self.held_time,
            held_input_id: self.held_input_id,
            all_inputs_count: self.all_inputs.len(),
        }
    }

    /// The state of every row when the list is built.
    pub fn initial_changes(&self, theme_color: u32) -> Vec<Change> {
        self.states
            .iter()
            .enumerate()
            .map(|(row, &state)| Change {
                row,
                state,
                color: color(state, theme_color),
            })
            .collect()
    }

    fn set_state(&mut self, row: usize, state: State, theme_color: u32, changes: &mut Vec<Change>) {
        if let Some(slot) = self.states.get_mut(row) {
            *slot = state;
            changes.push(Change {
                row,
                state,
                color: color(state, theme_color),
            });
        }
    }

    /// An input on the row `row`. `from_target`: it comes from the device being configured.
    pub fn input(
        &mut self,
        row: usize,
        from_target: bool,
        input: Input,
        host: &mut impl Host,
        mut move_next: impl FnMut() -> Option<usize>,
    ) -> InputResult {
        let mut result = InputResult::default();
        if !from_target || row >= self.rows.len() {
            return result;
        }

        if !self.configuring_row {
            if host.is_mapped_to(&self.ok_button, input) && input.value != 0 {
                self.configuring_row = true;
                self.set_state(row, State::Press, 0, &mut result.changes);
                result.stop_scrolling = true;
                result.handled = true;
            }
            return result;
        }

        if self.holding_input {
            self.all_inputs.push(input);
        }

        if filter_trigger(input) {
            result.handled = true;
            return result;
        }

        if input.value != 0 {
            if self.holding_input {
                result.handled = true;
                return result;
            }
            self.holding_input = true;
            self.held_input = input;
            self.held_time = 0;
            self.held_input_id = row;
            self.all_inputs.clear();
            self.all_inputs.push(input);
            result.handled = true;
            return result;
        }

        if !self.holding_input
            || self.held_input.device != input.device
            || self.held_input.id != input.id
            || self.held_input.kind != input.kind
        {
            result.handled = true;
            return result;
        }

        self.holding_input = false;
        if self.held_input.kind == TYPE_BUTTON {
            let alt_axis: Vec<Input> = self
                .all_inputs
                .iter()
                .copied()
                .filter(|candidate| {
                    candidate.device == self.held_input.device && candidate.kind == TYPE_AXIS
                })
                .collect();
            if alt_axis.len() >= 2 {
                let first = alt_axis[0].id;
                if alt_axis.iter().all(|axis| axis.id == first) {
                    self.held_input = alt_axis[0];
                }
            }
        }

        if self.assign(
            self.held_input,
            row,
            host,
            &mut result.changes,
            &mut result.assigned,
        ) {
            self.row_done(
                &mut move_next,
                &mut result.changes,
                &mut result.move_grid_cursor,
            );
        }
        self.all_inputs.clear();
        result.handled = true;
        result
    }

    fn assign(
        &mut self,
        input: Input,
        row: usize,
        host: &mut impl Host,
        changes: &mut Vec<Change>,
        assigned: &mut Option<Assigned>,
    ) -> bool {
        let Some(name) = self.rows.get(row).map(|row| row.name) else {
            return false;
        };

        if host.mapped_any(input) && !host.is_mapped_to(name.as_bytes(), input) && name != "hotkey"
        {
            self.set_state(row, State::AlreadyTaken, 0, changes);
            return false;
        }

        self.set_state(row, State::Assigned(input), 0, changes);
        let mut mapped = input;
        mapped.configured = true;
        host.map_input(name.as_bytes(), mapped);
        *assigned = Some(Assigned { row, input: mapped });
        true
    }

    pub fn clear_assignment(&mut self, row: usize, host: &mut impl Host) {
        if let Some(name) = self.rows.get(row).map(|row| row.name) {
            host.unmap_input(name.as_bytes());
        }
    }

    fn row_done(
        &mut self,
        move_next: &mut impl FnMut() -> Option<usize>,
        changes: &mut Vec<Change>,
        move_grid_cursor: &mut bool,
    ) {
        if self.configuring_all {
            if let Some(next) = move_next() {
                self.set_state(next, State::Press, 0, changes);
            } else {
                self.configuring_all = false;
                self.configuring_row = false;
                *move_grid_cursor = true;
            }
        } else {
            self.configuring_row = false;
        }
    }

    /// Advances the hold to skip. `theme_color`: the color of the text of the theme for "HOLD FOR %iS TO SKIP".
    pub fn update(
        &mut self,
        delta: i32,
        theme_color: u32,
        host: &mut impl Host,
        mut move_next: impl FnMut() -> Option<usize>,
    ) -> UpdateResult {
        let mut result = UpdateResult::default();
        if !(self.configuring_row
            && self.holding_input
            && self
                .rows
                .get(self.held_input_id)
                .is_some_and(|row| row.skippable))
        {
            return result;
        }

        let row = self.held_input_id;
        let previous_second = self.held_time / 1000;
        self.held_time = self.held_time.wrapping_add(delta);
        let current_second = self.held_time / 1000;

        if self.held_time >= HOLD_TO_SKIP_MS {
            self.set_state(row, State::NotDefined, theme_color, &mut result.changes);
            self.clear_assignment(row, host);
            self.holding_input = false;
            self.row_done(
                &mut move_next,
                &mut result.changes,
                &mut result.move_grid_cursor,
            );
        } else if previous_second != current_second {
            let seconds = HOLD_TO_SKIP_MS / 1000 - current_second;
            self.set_state(
                row,
                State::HoldToSkip(seconds),
                theme_color,
                &mut result.changes,
            );
        }
        result
    }

    pub fn ok(&self, host: &mut impl Host) -> OkResult {
        let mut input = Input::default();
        if host.get_input(b"hotkey", &mut input) {
            OkResult::Save
        } else {
            OkResult::AskForHotkey
        }
    }

    pub fn use_select_as_hotkey(&mut self, host: &mut impl Host) {
        let mut input = Input::default();
        let _ = host.get_input(b"Select", &mut input);
        host.map_input(b"hotkey", input);
    }

    pub fn disable_hotkey(&mut self, host: &mut impl Host) {
        host.map_input(b"hotkey", Input::new(DEVICE_KEYBOARD, TYPE_KEY, 0, 1, true));
    }
}

/// Whether a mapped input matches an input, as `InputConfig` does. It reuses the Rust rule of `inputs.rs`.
pub fn matches(mapped: &Input, used: &Input) -> bool {
    mapped.configured
        && RawInput {
            kind: mapped.kind,
            id: mapped.id,
            value: mapped.value,
        }
        .is(&RawInput {
            kind: used.kind,
            id: used.id,
            value: used.value,
        })
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeMap;

    struct Config {
        mappings: BTreeMap<String, Input>,
    }

    impl Config {
        fn new() -> Self {
            Self {
                mappings: BTreeMap::new(),
            }
        }

        fn map(&mut self, name: &str, input: Input) {
            self.mappings.insert(name.to_ascii_lowercase(), input);
        }

        fn get(&self, name: &str) -> Option<Input> {
            self.mappings.get(&name.to_ascii_lowercase()).copied()
        }
    }

    impl Host for Config {
        fn mapped_any(&mut self, input: Input) -> bool {
            self.mappings
                .values()
                .any(|mapped| mapped.device == input.device && matches(mapped, &input))
        }

        fn is_mapped_to(&mut self, name: &[u8], input: Input) -> bool {
            let name = std::str::from_utf8(name).unwrap_or_default();
            self.get(name)
                .is_some_and(|mapped| matches(&mapped, &input))
        }

        fn map_input(&mut self, name: &[u8], input: Input) {
            self.map(std::str::from_utf8(name).unwrap_or_default(), input);
        }

        fn unmap_input(&mut self, name: &[u8]) {
            self.mappings.remove(
                &std::str::from_utf8(name)
                    .unwrap_or_default()
                    .to_ascii_lowercase(),
            );
        }

        fn get_input(&mut self, name: &[u8], input: &mut Input) -> bool {
            let name = std::str::from_utf8(name).unwrap_or_default();
            if let Some(found) = self.get(name) {
                *input = found;
                true
            } else {
                false
            }
        }

        fn clear(&mut self) {
            self.mappings.clear();
        }
    }

    fn button(id: i32, value: i32) -> Input {
        Input::new(0, TYPE_BUTTON, id, value, false)
    }

    fn open(reconfigure_all: bool, config: &mut Config) -> (Dialog, Vec<Row>) {
        let rows = rows(
            Device {
                id: 0,
                buttons: 10,
                axes: 4,
                hats: 1,
            },
            false,
        );
        let dialog = Dialog::new(rows.clone(), b"a", reconfigure_all, config);
        (dialog, rows)
    }

    #[test]
    fn table_and_skippable_rows() {
        let keyboard = rows(
            Device {
                id: -1,
                buttons: 0,
                axes: 0,
                hats: 0,
            },
            false,
        );
        assert_eq!(keyboard.len(), 21);
        assert_eq!(keyboard[0].name, "b");
        assert_eq!(keyboard[1].name, "a");
        assert_eq!(keyboard[1].display, "EAST");
        assert_eq!(keyboard[20].name, "hotkey");
        assert!(!keyboard[6].skippable);
        assert!(keyboard[2].skippable);

        let keyboard_inverted = rows(
            Device {
                id: -1,
                buttons: 0,
                axes: 0,
                hats: 0,
            },
            true,
        );
        assert_eq!(keyboard_inverted[0].name, "a");
        assert_eq!(keyboard_inverted[1].name, "b");
        assert_eq!(keyboard_inverted[1].display, "EAST");

        let no_buttons = rows(
            Device {
                id: 0,
                buttons: 1,
                axes: 2,
                hats: 0,
            },
            false,
        );
        assert!(no_buttons[1].skippable);
        assert!(no_buttons[6].skippable && no_buttons[9].skippable);

        let small_pad = rows(
            Device {
                id: 0,
                buttons: 5,
                axes: 0,
                hats: 0,
            },
            false,
        );
        assert!(small_pad[1].skippable);
        let small_with_axis = rows(
            Device {
                id: 0,
                buttons: 5,
                axes: 1,
                hats: 0,
            },
            false,
        );
        assert!(!small_with_axis[1].skippable);

        let hats = rows(
            Device {
                id: 0,
                buttons: 10,
                axes: 4,
                hats: 1,
            },
            false,
        );
        assert!(!hats[1].skippable);
        assert!(!hats[6].skippable && !hats[9].skippable);
        assert_eq!(
            (device_title(-1), device_title(-2), device_title(0)),
            (
                DeviceTitle::Keyboard,
                DeviceTitle::Cec,
                DeviceTitle::Gamepad(1)
            )
        );
    }

    #[test]
    fn starts_and_assigns() {
        let mut config = Config::new();
        let ok = Input::new(0, TYPE_BUTTON, 9, 1, true);
        config.map("a", ok);
        config.map("up", Input::new(0, TYPE_BUTTON, 3, 1, true));
        let (mut dialog, _) = open(false, &mut config);
        assert_eq!(
            dialog.status(),
            Status {
                configuring_row: false,
                configuring_all: false,
                ..Status::default()
            }
        );

        let mut next = || None;
        // Not the target.
        assert!(
            !dialog
                .input(0, false, button(1, 1), &mut config, &mut next)
                .handled
        );
        // A release does not start.
        assert!(
            !dialog
                .input(0, true, button(9, 0), &mut config, &mut next)
                .handled
        );
        let start = dialog.input(0, true, ok, &mut config, &mut next);
        assert!(start.handled && start.stop_scrolling);
        assert_eq!(
            start.changes,
            [Change {
                row: 0,
                state: State::Press,
                color: COLOR_PRESS
            }]
        );
        assert!(dialog.status().configuring_row);
        // Releasing the OK button does nothing: nothing was held.
        let release_ok = dialog.input(0, true, button(9, 0), &mut config, &mut next);
        assert!(release_ok.handled && release_ok.changes.is_empty());

        // Capture a button.
        let capture = dialog.input(0, true, button(1, 1), &mut config, &mut next);
        assert!(capture.handled && capture.changes.is_empty());
        assert!(dialog.status().holding_input);
        let done = dialog.input(0, true, button(1, 0), &mut config, &mut next);
        assert!(done.handled && !done.stop_scrolling && !done.move_grid_cursor);
        assert_eq!(
            done.changes,
            [Change {
                row: 0,
                state: State::Assigned(Input::new(0, TYPE_BUTTON, 1, 1, false)),
                color: COLOR_ASSIGNED
            }]
        );
        let assigned = done.assigned.unwrap();
        assert_eq!(assigned.row, 0);
        assert!(assigned.input.configured);
        assert_eq!(
            config.get("b"),
            Some(Input::new(0, TYPE_BUTTON, 1, 1, true))
        );
        assert!(!dialog.status().holding_input);
        assert!(!dialog.status().configuring_row);

        // A second press with the same input is allowed.
        let start = dialog.input(0, true, ok, &mut config, &mut next);
        assert!(start.stop_scrolling);
        dialog.input(0, true, button(1, 1), &mut config, &mut next);
        let same = dialog.input(0, true, button(1, 0), &mut config, &mut next);
        assert!(same.assigned.is_some());

        // An input already mapped to another row is refused.
        let start = dialog.input(0, true, ok, &mut config, &mut next);
        assert!(start.stop_scrolling);
        let capture = dialog.input(0, true, button(3, 1), &mut config, &mut next);
        assert!(capture.changes.is_empty());
        let conflict = dialog.input(0, true, button(3, 0), &mut config, &mut next);
        assert_eq!(
            conflict.changes,
            [Change {
                row: 0,
                state: State::AlreadyTaken,
                color: COLOR_ERROR
            }]
        );
        assert!(conflict.assigned.is_none());
        assert_eq!(
            config.get("up"),
            Some(Input::new(0, TYPE_BUTTON, 3, 1, true))
        );
        assert_eq!(
            config.get("b"),
            Some(Input::new(0, TYPE_BUTTON, 1, 1, true))
        );
    }

    #[test]
    fn alternate_axis_and_all_rows() {
        let mut config = Config::new();
        let rows = rows(
            Device {
                id: 0,
                buttons: 10,
                axes: 4,
                hats: 0,
            },
            false,
        );
        let mut cursor = 0usize;
        let mut dialog = Dialog::new(rows, b"a", true, &mut config);
        assert!(config.mappings.is_empty());
        let initial = dialog.initial_changes(0x123456FF);
        assert_eq!(initial.len(), 21);
        assert_eq!(initial[0].state, State::Press);
        assert_eq!(initial[1].state, State::NotDefined);
        assert_eq!(initial[1].color, COLOR_NOT_DEFINED);

        // Row 0 is already configuring all. A trigger is reported as a button and two axis events of the same axis.
        let move_next = |cursor: &mut usize| {
            if *cursor + 1 < 21 {
                *cursor += 1;
                Some(*cursor)
            } else {
                None
            }
        };
        let mut next = || move_next(&mut cursor);
        dialog.input(0, true, button(7, 1), &mut config, &mut next);
        dialog.input(
            0,
            true,
            Input::new(0, TYPE_AXIS, 4, 1, false),
            &mut config,
            &mut next,
        );
        dialog.input(
            0,
            true,
            Input::new(0, TYPE_AXIS, 4, 0, false),
            &mut config,
            &mut next,
        );
        let done = dialog.input(0, true, button(7, 0), &mut config, &mut next);
        assert_eq!(
            done.changes,
            [
                Change {
                    row: 0,
                    state: State::Assigned(Input::new(0, TYPE_AXIS, 4, 1, false)),
                    color: COLOR_ASSIGNED
                },
                Change {
                    row: 1,
                    state: State::Press,
                    color: COLOR_PRESS
                }
            ]
        );
        assert_eq!(cursor, 1);
        assert_eq!(config.get("b"), Some(Input::new(0, TYPE_AXIS, 4, 1, true)));
        assert!(dialog.status().configuring_all);
        assert_eq!(dialog.status().all_inputs_count, 0);

        // Two different axes: the button stays.
        let done_button = |dialog: &mut Dialog, config: &mut Config, cursor: &mut usize| {
            let mut next = || {
                if *cursor + 1 < 21 {
                    *cursor += 1;
                    Some(*cursor)
                } else {
                    None
                }
            };
            dialog.input(1, true, button(8, 1), config, &mut next);
            dialog.input(
                1,
                true,
                Input::new(0, TYPE_AXIS, 4, 1, false),
                config,
                &mut next,
            );
            dialog.input(
                1,
                true,
                Input::new(0, TYPE_AXIS, 5, 1, false),
                config,
                &mut next,
            );
            dialog.input(1, true, button(8, 0), config, &mut next)
        };
        let done = done_button(&mut dialog, &mut config, &mut cursor);
        assert_eq!(cursor, 2);
        assert_eq!(
            config.get("a"),
            Some(Input::new(0, TYPE_BUTTON, 8, 1, true))
        );
        assert_eq!(done.changes[0].row, 1);

        // Configuring all reaches the end: the grid cursor moves to the buttons.
        let finish = |dialog: &mut Dialog, config: &mut Config| {
            for row in 2..21 {
                let input = Input::new(0, TYPE_BUTTON, 100 + row as i32, 1, false);
                let mut next = || {
                    if row + 1 < 21 {
                        Some(row + 1)
                    } else {
                        None
                    }
                };
                dialog.input(row, true, input, config, &mut next);
                let release = Input { value: 0, ..input };
                let done = dialog.input(row, true, release, config, &mut next);
                if row == 20 {
                    return done;
                }
            }
            unreachable!()
        };
        // Start row 2 from configuring all (row 1 done moved to row 2).
        let last = finish(&mut dialog, &mut config);
        assert!(last.move_grid_cursor);
        assert!(!dialog.status().configuring_row);
        assert!(!dialog.status().configuring_all);
    }

    #[test]
    fn hold_to_skip_and_texts() {
        let mut config = Config::new();
        let ok = Input::new(0, TYPE_BUTTON, 9, 1, true);
        config.map("a", ok);
        config.map("x", button(1, 1));
        let device = Device {
            id: 0,
            buttons: 10,
            axes: 4,
            hats: 0,
        };
        let mut dialog = Dialog::new(rows(device, false), b"a", false, &mut config);
        let mut next = || None;
        // Start configuring row 2 (x, skippable), release the OK button, then hold the new input.
        assert!(
            dialog
                .input(2, true, ok, &mut config, &mut next)
                .stop_scrolling
        );
        assert!(
            dialog
                .input(2, true, button(9, 0), &mut config, &mut next)
                .handled
        );
        assert!(
            dialog
                .input(2, true, button(1, 1), &mut config, &mut next)
                .handled
        );
        assert_eq!(dialog.status().held_time, 0);
        assert!(dialog.status().holding_input);
        assert_eq!(dialog.status().held_input_id, 2);
        assert_eq!(dialog.status().all_inputs_count, 1);

        // Not enough time yet: the text does not change.
        let update = dialog.update(999, 0x123456FF, &mut config, &mut next);
        assert!(update.changes.is_empty());
        assert_eq!(dialog.status().held_time, 999);

        // The next millisecond skips the row.
        let update = dialog.update(1, 0x123456FF, &mut config, &mut next);
        assert_eq!(
            update.changes,
            [Change {
                row: 2,
                state: State::NotDefined,
                color: COLOR_NOT_DEFINED
            }]
        );
        assert_eq!(config.get("x"), None);
        assert!(!dialog.status().holding_input);

        // The old C++ text for HOLD FOR %iS TO SKIP is still reachable with a negative delta.
        let mut dialog2 = Dialog::new(rows(device, false), b"a", false, &mut config);
        dialog2.input(2, true, ok, &mut config, &mut next);
        dialog2.input(2, true, button(9, 0), &mut config, &mut next);
        dialog2.input(2, true, button(1, 1), &mut config, &mut next);
        let update = dialog2.update(-2000, 0x123456FF, &mut config, &mut next);
        assert_eq!(
            update.changes,
            [Change {
                row: 2,
                state: State::HoldToSkip(3),
                color: 0x123456FF
            }]
        );
        assert_eq!(State::HoldToSkip(3).wording(), Wording::HoldFor(3));
        assert_eq!(
            State::Assigned(button(1, 1)).wording(),
            Wording::Assigned(button(1, 1))
        );
        assert_eq!(State::Press.wording(), Wording::Press);
        assert_eq!(State::NotDefined.wording(), Wording::NotDefined);
        assert_eq!(State::AlreadyTaken.wording(), Wording::AlreadyTaken);

        // A row that is not skippable never advances the timer.
        let mut dialog3 = Dialog::new(
            rows(
                Device {
                    id: 0,
                    buttons: 10,
                    axes: 4,
                    hats: 1,
                },
                false,
            ),
            b"a",
            false,
            &mut config,
        );
        dialog3.input(6, true, ok, &mut config, &mut next);
        dialog3.input(6, true, button(9, 0), &mut config, &mut next);
        dialog3.input(6, true, button(2, 1), &mut config, &mut next);
        assert!(dialog3.status().holding_input);
        assert!(dialog3
            .update(5000, 0, &mut config, &mut next)
            .changes
            .is_empty());
        assert_eq!(dialog3.status().held_time, 0);
    }

    #[test]
    fn ok_and_hotkey() {
        let mut config = Config::new();
        let rows = rows(
            Device {
                id: 0,
                buttons: 10,
                axes: 4,
                hats: 0,
            },
            false,
        );
        let mut dialog = Dialog::new(rows, b"a", false, &mut config);
        assert_eq!(dialog.ok(&mut config), OkResult::AskForHotkey);

        // Without select, the default Input is mapped, as the C++ code does.
        dialog.use_select_as_hotkey(&mut config);
        assert_eq!(config.get("hotkey"), Some(Input::default()));

        config.map("hotkey", button(4, 1));
        assert_eq!(dialog.ok(&mut config), OkResult::Save);

        config.mappings.remove("hotkey");
        config.map("select", Input::new(0, TYPE_BUTTON, 5, 1, true));
        dialog.use_select_as_hotkey(&mut config);
        assert_eq!(
            config.get("hotkey"),
            Some(Input::new(0, TYPE_BUTTON, 5, 1, true))
        );

        dialog.disable_hotkey(&mut config);
        assert_eq!(
            config.get("hotkey"),
            Some(Input::new(DEVICE_KEYBOARD, TYPE_KEY, 0, 1, true))
        );

        assert!(matches(
            &Input::new(0, TYPE_AXIS, 1, 1, true),
            &Input::new(0, TYPE_AXIS, 1, 1, false)
        ));
        assert!(matches(
            &Input::new(0, TYPE_AXIS, 1, 1, true),
            &Input::new(0, TYPE_AXIS, 1, 0, false)
        ));
        assert!(!matches(
            &Input::new(0, TYPE_AXIS, 1, 1, true),
            &Input::new(0, TYPE_AXIS, 1, -1, false)
        ));
    }

    #[test]
    fn dialog_geometry() {
        assert_eq!(
            dialog_size(true, 1000, 600),
            DialogSize {
                width: 1000.0,
                height: 600.0
            }
        );
        assert_eq!(
            dialog_size(false, 1000, 600),
            DialogSize {
                width: 600.0,
                height: 450.0
            }
        );
        let rows = dialog_rows(0.0, 0.0, 0.0, 0.0, 100.0, 50.0);
        assert_eq!(
            rows,
            DialogRows {
                title: 0.0,
                subtitle1: 0.0,
                subtitle2: 0.0,
                list: 52.0,
                buttons: 0.0,
            }
        );
        let rows = dialog_rows(20.0, 15.0, 12.0, 40.0, 600.0, 30.0);
        assert_eq!(
            (rows.title, rows.subtitle1, rows.subtitle2, rows.buttons),
            (20.0, 15.0, 12.0, 40.0)
        );
        assert_eq!(rows.list, 512.0);
    }
}
