//! The pure rules and state of the inputs that the C++ host keeps around its SDL, evdev, udev and settings calls:
//! the mappings of a controller, the text of an input, the order of the configuration files, the names of the
//! HDMI-CEC keys, the power saver and the button names of `MultiStateInput`.

use crate::compare;
use crate::inputs::{Input as RawInput, Kind};
use crate::pad_config;
use crate::window;

pub const DEVICE_KEYBOARD: i32 = -1;
pub const DEVICE_CEC: i32 = -2;
pub const DEVICE_MOUSE: i32 = -3;
pub const DEVICE_GUN: i32 = -4;

pub const TYPE_AXIS: i32 = Kind::Axis as i32;
pub const TYPE_BUTTON: i32 = Kind::Button as i32;
pub const TYPE_HAT: i32 = Kind::Hat as i32;
pub const TYPE_KEY: i32 = 3;
pub const TYPE_CEC_BUTTON: i32 = 4;
pub const TYPE_COUNT: i32 = 5;

/// An input of a device, as `Input` in `InputConfig.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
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

    fn raw(&self) -> RawInput {
        RawInput {
            kind: self.kind,
            id: self.id,
            value: self.value,
        }
    }

    /// Whether `used` is this input, as `isSameInput` of `InputConfig.cpp`: the mapping must be configured.
    pub fn matches(&self, used: &Self) -> bool {
        self.configured && self.raw().is(&used.raw())
    }
}

/// The direction of a hat, in the order of the C++ `Input::getHatDir`.
pub fn hat_direction(value: i32) -> &'static [u8] {
    if value & 0x01 != 0 {
        b"up"
    } else if value & 0x04 != 0 {
        b"down"
    } else if value & 0x08 != 0 {
        b"left"
    } else if value & 0x02 != 0 {
        b"right"
    } else {
        b"neutral?"
    }
}

/// The text of an input, as `Input::string()` builds it. The key and CEC names are given by the host.
pub fn input_text(input: &Input, key_name: &[u8], cec_name: &[u8]) -> Vec<u8> {
    match input.kind {
        TYPE_BUTTON => format!("Button {}", input.id).into_bytes(),
        TYPE_AXIS => {
            let sign = if input.value > 0 { '+' } else { '-' };
            format!("Axis {}{sign}", input.id).into_bytes()
        }
        TYPE_HAT => {
            let mut out = format!("Hat {} ", input.id).into_bytes();
            out.extend_from_slice(hat_direction(input.value));
            out
        }
        TYPE_KEY => [b"Key ".as_slice(), key_name].concat(),
        TYPE_CEC_BUTTON => [b"CEC-Button ".as_slice(), cec_name].concat(),
        _ => b"Input to string error".to_vec(),
    }
}

/// The mappings of one device: the names are compared in lower case, as the `std::map` of `InputConfig` did.
#[derive(Debug, Default)]
pub struct InputConfig {
    inputs: std::collections::BTreeMap<Vec<u8>, Input>,
}

impl InputConfig {
    pub fn clear(&mut self) {
        self.inputs.clear();
    }

    pub fn is_configured(&self) -> bool {
        !self.inputs.is_empty()
    }

    fn key(name: &[u8]) -> Vec<u8> {
        name.to_ascii_lowercase()
    }

    pub fn map_input(&mut self, name: &[u8], input: Input) {
        self.inputs.insert(Self::key(name), input);
    }

    pub fn unmap_input(&mut self, name: &[u8]) {
        self.inputs.remove(&Self::key(name));
    }

    pub fn get(&self, name: &[u8]) -> Option<Input> {
        self.inputs.get(&Self::key(name)).copied()
    }

    pub fn is_mapped_to(&self, name: &[u8], input: &Input, reversed_axis: bool) -> bool {
        let Some(mut mapped) = self.get(name) else {
            return false;
        };
        if reversed_axis {
            mapped.value = mapped.value.wrapping_neg();
        }
        mapped.matches(input)
    }

    pub fn is_mapped_like(&self, name: &[u8], input: &Input) -> bool {
        if self.is_mapped_to(name, input, false) {
            return true;
        }
        let Some(name) = std::str::from_utf8(name).ok() else {
            return false;
        };
        let Some((stick, reversed)) = pad_config::stick(name.as_bytes()) else {
            return false;
        };
        self.is_mapped_to(stick.as_bytes(), input, reversed)
    }

    pub fn mapped_to(&self, input: &Input) -> Vec<Vec<u8>> {
        self.inputs
            .iter()
            .filter(|(_, mapped)| mapped.device == input.device && mapped.matches(input))
            .map(|(name, _)| name.clone())
            .collect()
    }

    pub fn entries(&self) -> impl Iterator<Item = (&[u8], &Input)> {
        self.inputs
            .iter()
            .map(|(name, input)| (name.as_slice(), input))
    }
}

/// The sort path of a device: its parent under udev when it has one, else its own path.
pub fn sort_device_path<'a>(parent: &'a [u8], path: &'a [u8]) -> &'a [u8] {
    if parent.is_empty() {
        path
    } else {
        parent
    }
}

/// The buttons OK and Back, from `InvertButtons` and the build's `INVERTEDINPUTCONFIG`.
/// Returns the bytes `b'a'` or `b'b'` for each one.
pub fn action_buttons(invert_buttons: bool, inverted_build: bool) -> (u8, u8) {
    if inverted_build {
        if invert_buttons {
            (b'b', b'a')
        } else {
            (b'a', b'b')
        }
    } else if invert_buttons {
        (b'a', b'b')
    } else {
        (b'b', b'a')
    }
}

/// Whether A is the south button, as `buttonSign` computes it.
pub fn button_is_a_south(invert_buttons: bool, inverted_build: bool) -> bool {
    inverted_build && !invert_buttons
}

/// A button of a gun and the code of the kernel that reports it.
pub const DEFAULT_GUN_MAPPINGS: [(&[u8], i32); 6] = [
    (b"up", 0x105),     // BTN_5
    (b"down", 0x106),   // BTN_6
    (b"left", 0x107),   // BTN_7
    (b"right", 0x108),  // BTN_8
    (b"start", 0x112),  // BTN_MIDDLE
    (b"select", 0x101), // BTN_1
];

/// The path SDL uses for a pad that has none: its place on four digits, then its GUID.
pub fn fallback_device_path(index: i32, guid: &[u8]) -> Vec<u8> {
    let number = index.to_string();
    let mut out = Vec::with_capacity(4 + 1 + guid.len());
    out.extend(std::iter::repeat_n(
        b'0',
        4usize.saturating_sub(number.len()),
    ));
    out.extend_from_slice(number.as_bytes());
    out.push(b'@');
    out.extend_from_slice(guid);
    out
}

/// The key that identifies the initial value of an axis: `axis@guid`.
pub fn axis_initial_key(axis: i32, guid: &[u8]) -> Vec<u8> {
    let mut out = axis.to_string().into_bytes();
    out.push(b'@');
    out.extend_from_slice(guid);
    out
}

/// Whether the battery of a pad is for this configuration: by its path when the device has one, else by its GUID.
pub fn battery_target_matches(
    config_path: &[u8],
    config_guid: &[u8],
    device: &[u8],
    device_path: &[u8],
) -> bool {
    if device_path.is_empty() {
        compare::compare_ignore_case(config_guid, device) == 0
    } else {
        compare::compare_ignore_case(config_path, device_path) == 0
    }
}

/// The number of devices that have a configuration: the joysticks, the keyboard and the CEC remote.
pub fn configured_device_count(joysticks: &[bool], keyboard: bool, cec: bool) -> i32 {
    let joysticks = joysticks.iter().filter(|configured| **configured).count();
    (joysticks + usize::from(keyboard) + usize::from(cec)) as i32
}

/// One step of `InputManager::loadInputConfig`, in its order.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ConfigStep {
    UserExact = 0,
    SharedExact = 1,
    KeyboardDefaults = 2,
    Batocera = 3,
    UserApproximate = 4,
    SharedApproximate = 5,
}

pub fn config_load_steps(device_id: i32) -> Vec<ConfigStep> {
    let mut steps = vec![ConfigStep::UserExact, ConfigStep::SharedExact];
    if device_id == DEVICE_KEYBOARD {
        steps.push(ConfigStep::KeyboardDefaults);
    }
    if device_id >= 0 {
        steps.push(ConfigStep::Batocera);
    }
    steps.push(ConfigStep::UserApproximate);
    steps.push(ConfigStep::SharedApproximate);
    steps
}

/// What the keyboard of the host answers while looking for the key of an event.
pub trait KeyboardHost {
    fn is_used(&mut self, key: i32) -> bool;
    fn key_from_scancode(&mut self) -> i32;
}

/// The key SDL reports, with the fallbacks of `keyboardKeyId`: keypad Enter acts as Return, and the key written on
/// the layout replaces the physical one when the keyboard maps it.
pub fn keyboard_key_id(
    has_config: bool,
    key: i32,
    is_keypad_enter: bool,
    host: &mut impl KeyboardHost,
) -> i32 {
    if !has_config || host.is_used(key) {
        return key;
    }
    if is_keypad_enter {
        return 13; // SDLK_RETURN
    }
    let written = host.key_from_scancode();
    if host.is_used(written) {
        written
    } else {
        key
    }
}

/// The name of the button of `MultiStateInput`: the OK and Back names follow the current buttons.
pub fn multi_state_button_name<'a>(name: &'a [u8], ok: &'a [u8], back: &'a [u8]) -> &'a [u8] {
    match name {
        b"OK" => ok,
        b"BACK" => back,
        _ => name,
    }
}

/// The kind of a CEC alert, as libcec numbers it.
pub fn cec_alert_string(code: u32) -> &'static [u8] {
    match code {
        0x00 => b"Service-Device",
        0x01 => b"Connection-Lost",
        0x02 => b"Permission-Error",
        0x03 => b"Port-Busy",
        0x04 => b"Physical-Address-Error",
        0x05 => b"TV-Poll-Failed",
        _ => b"Unknown",
    }
}

/// The opcode of a CEC command, as libcec numbers it.
pub fn cec_opcode_string(code: u32) -> &'static [u8] {
    match code {
        0x82 => b"Active-Source",
        0x04 => b"Image-View-On",
        0x0D => b"Text-View-On",
        0x9D => b"Inactive-Source",
        0x85 => b"Request-Active-Source",
        0x80 => b"Routing-Change",
        0x81 => b"Routing-Information",
        0x86 => b"Set-Stream-Path",
        0x36 => b"Standby",
        0x0B => b"Record-Off",
        0x09 => b"Record-On",
        0x0A => b"Record-Status",
        0x0F => b"Record-TV-Screen",
        0x33 => b"Clear-Analogue-Timer",
        0x99 => b"Clear-Digital-Timer",
        0xA1 => b"Clear-External-Timer",
        0x34 => b"Set-Analogue-Timer",
        0x97 => b"Set-Digital-Timer",
        0xA2 => b"Set-External-Timer",
        0x67 => b"Set-Timer-Program-Title",
        0x43 => b"Timer-Cleared-Status",
        0x35 => b"Timer-Status",
        0x9E => b"CEC-Version",
        0x9F => b"Get-CEC-Version",
        0x83 => b"Give-Physical-Address",
        0x91 => b"Get-Menu-Language",
        0x84 => b"Report-Physical-Address",
        0x32 => b"Set-Menu-Language",
        0x42 => b"Deck-Control",
        0x1B => b"Deck-Status",
        0x1A => b"Give-Deck-Status",
        0x41 => b"Play",
        0x08 => b"Give-Tuner-Device-Status",
        0x92 => b"Select-Analogue-Service",
        0x93 => b"Select-Digital-Service",
        0x07 => b"Tuner-Device-Status",
        0x06 => b"Tuner-Step-Decrement",
        0x05 => b"Tuner-Step-Increment",
        0x87 => b"Device-Vendor-ID",
        0x8C => b"Give-Device-Vendor-ID",
        0x89 => b"Vendor-Command",
        0xA0 => b"Vendor-Command-With-ID",
        0x8A => b"Vendor-Remote-Button-Down",
        0x8B => b"Vendor-Remote-Button-Up",
        0x64 => b"Set-OSD-String",
        0x46 => b"Give-OSD-Name",
        0x47 => b"Set-OSD-Name",
        0x8D => b"Menu-Request",
        0x8E => b"Menu-Status",
        0x44 => b"User-Control-Pressed",
        0x45 => b"User-Control-Release",
        0x8F => b"Give-Device-Power-Status",
        0x90 => b"Report-Power-Status",
        0x00 => b"Feature-Abort",
        0xFF => b"Abort",
        0x71 => b"Give-Audio-Status",
        0x7D => b"Give-System-Audio-Mode-Status",
        0x7A => b"Report-Audio-Status",
        0x72 => b"Set-System-Audio-Mode",
        0x70 => b"System-Audio-Mode-Request",
        0x7E => b"System-Audio-Mode-Status",
        0x9A => b"Set-Audio-Rate",
        0xC0 => b"Start-Arc",
        0xC1 => b"Report-Arc-Started",
        0xC2 => b"Report-Arc-Ended",
        0xC3 => b"Request-Arc-Start",
        0xC4 => b"Request-Arc-End",
        0xC5 => b"End-Arc",
        0xF8 => b"CDC",
        0xFD => b"None",
        _ => b"Unknown",
    }
}

/// The key of a CEC remote, as libcec numbers it.
pub fn cec_key_code_string(code: u32) -> &'static [u8] {
    match code {
        0x00 => b"Select",
        0x01 => b"Up",
        0x02 => b"Down",
        0x03 => b"Left",
        0x04 => b"Right",
        0x05 => b"Right-Up",
        0x06 => b"Right-Down",
        0x07 => b"Left-Up",
        0x08 => b"Left-Down",
        0x09 => b"Root-Menu",
        0x0A => b"Setup-Menu",
        0x0B => b"Contents-Menu",
        0x0C => b"Favorite-Menu",
        0x0D => b"Exit",
        0x10 => b"Top-Menu",
        0x11 => b"DVD-Menu",
        0x1D => b"Number-Entry-Mode",
        0x1E => b"Number11",
        0x1F => b"Number12",
        0x20 => b"Number0",
        0x21 => b"Number1",
        0x22 => b"Number2",
        0x23 => b"Number3",
        0x24 => b"Number4",
        0x25 => b"Number5",
        0x26 => b"Number6",
        0x27 => b"Number7",
        0x28 => b"Number8",
        0x29 => b"Number9",
        0x2A => b"Dot",
        0x2B => b"Enter",
        0x2C => b"Clear",
        0x2F => b"Next-Favorite",
        0x30 => b"Channel-Up",
        0x31 => b"Channel-Down",
        0x32 => b"Previous-Channel",
        0x33 => b"Sound-Select",
        0x34 => b"Input-Select",
        0x35 => b"Display-Information",
        0x36 => b"Help",
        0x37 => b"Page-Up",
        0x38 => b"Page-Down",
        0x40 => b"Power",
        0x41 => b"Volume-Up",
        0x42 => b"Volume-Down",
        0x43 => b"Mute",
        0x44 => b"Play",
        0x45 => b"Stop",
        0x46 => b"Pause",
        0x47 => b"Record",
        0x48 => b"Rewind",
        0x49 => b"Fast-Forward",
        0x4A => b"Eject",
        0x4B => b"Forward",
        0x4C => b"Backward",
        0x4D => b"Stop-Record",
        0x4E => b"Pause-Record",
        0x50 => b"Angle",
        0x51 => b"Sub-Picture",
        0x52 => b"Video-On-Demand",
        0x53 => b"Electronic-Program-Guide",
        0x54 => b"Timer-Programming",
        0x55 => b"Initial-Configuration",
        0x56 => b"Select-Broadcast-Type",
        0x57 => b"Select-Sound-Presentation",
        0x60 => b"Play-Function",
        0x61 => b"Pause-Play-Function",
        0x62 => b"Record-Function",
        0x63 => b"Pause-Record-Function",
        0x64 => b"Stop-Function",
        0x65 => b"Mute-Function",
        0x66 => b"Restore-Volume-Function",
        0x67 => b"Tune-Function",
        0x68 => b"Select-Media-Function",
        0x69 => b"Select-AV-Input-Function",
        0x6A => b"Select-Audio-Input-Function",
        0x6B => b"Power-Toggle-Function",
        0x6C => b"Power-Off-Function",
        0x6D => b"Power-On-Function",
        0x71 => b"F1-Blue",
        0x72 => b"F2-Red",
        0x73 => b"F3-Green",
        0x74 => b"F4-Yellow",
        0x75 => b"F5",
        0x76 => b"Data",
        0x91 => b"AN-Return",
        0x96 => b"AN-Channels-List",
        _ => b"Unknown",
    }
}

/// The state and rules of `PowerSaver`: whether it sleeps, the timeouts and how many parts pause it.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct PowerSaver {
    has_pushed_event: bool,
    state: bool,
    running_screen_saver: bool,
    mode: i32,
    wakeup_timeout: i32,
    screen_saver_timeout: i32,
    pause_counter: i32,
}

impl Default for PowerSaver {
    fn default() -> Self {
        Self {
            has_pushed_event: false,
            state: false,
            running_screen_saver: false,
            mode: -1, // DISABLED
            wakeup_timeout: -1,
            screen_saver_timeout: -1,
            pause_counter: 0,
        }
    }
}

impl PowerSaver {
    /// Whether a refresh event is needed: one was not pushed yet and the saver is on.
    pub fn wants_refresh_event(&self) -> bool {
        !self.has_pushed_event && self.state
    }

    pub fn mark_pushed(&mut self) {
        self.has_pushed_event = true;
    }

    pub fn reset_refresh_event(&mut self) {
        self.has_pushed_event = false;
    }

    /// Sets the state; whether the host has to call pushRefreshEvent after it.
    pub fn set_state(&mut self, state: bool, enabled: bool) -> bool {
        if self.state == enabled && state {
            return false;
        }
        self.state = enabled && state;
        state
    }

    pub fn get_state(&self) -> bool {
        self.state
    }

    pub fn get_timeout(&self) -> i32 {
        if self.mode == 200 || self.mode == 3000 {
            if self.running_screen_saver {
                self.wakeup_timeout
            } else {
                self.screen_saver_timeout
            }
        } else {
            40
        }
    }

    /// Updates the timeouts from the screensaver settings; the host keeps them in `Settings`.
    pub fn update_timeouts(
        &mut self,
        behavior: &[u8],
        time: i32,
        video_time: i32,
        image_time: i32,
    ) {
        let times = window::Screensaver {
            behavior,
            time,
            video_time,
            image_time,
        };
        let (start, next) = window::power_timeouts(self.mode, &times);
        self.screen_saver_timeout = start;
        self.wakeup_timeout = next;
    }

    pub fn get_mode(&self) -> i32 {
        self.mode
    }

    /// Updates the mode from its setting name, then the timeouts.
    pub fn update_mode(
        &mut self,
        name: &[u8],
        behavior: &[u8],
        time: i32,
        video_time: i32,
        image_time: i32,
    ) {
        self.mode = window::power_mode(name);
        self.update_timeouts(behavior, time, video_time, image_time);
    }

    pub fn pause(&mut self) {
        self.pause_counter += 1;
        self.state = false;
    }

    /// Resumes after a pause; whether the host has to call pushRefreshEvent.
    pub fn resume(&mut self, enabled: bool) -> bool {
        self.pause_counter -= 1;
        if self.pause_counter < 0 {
            self.pause_counter = 0;
        }
        if self.pause_counter == 0 {
            self.set_state(true, enabled)
        } else {
            false
        }
    }

    /// Locks the state; whether the host has to call pushRefreshEvent.
    pub fn lock(&mut self, state: bool, enabled: bool) -> bool {
        if state {
            if self.pause_counter == 0 {
                self.set_state(true, enabled)
            } else {
                false
            }
        } else {
            self.set_state(false, enabled)
        }
    }

    /// Tells the saver whether a screensaver is running; whether the host has to call setState(!state).
    pub fn running_screen_saver(&mut self, state: bool) -> bool {
        self.running_screen_saver = state;
        self.wakeup_timeout < self.mode
    }

    pub fn is_screen_saver_active(&self) -> bool {
        self.running_screen_saver
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn input(kind: i32, id: i32, value: i32) -> Input {
        Input::new(0, kind, id, value, true)
    }

    #[test]
    fn hat_directions_and_texts() {
        assert_eq!(hat_direction(0), b"neutral?");
        assert_eq!(hat_direction(0x01 | 0x04), b"up");
        assert_eq!(hat_direction(0x04 | 0x08), b"down");
        assert_eq!(hat_direction(0x08 | 0x02), b"left");
        assert_eq!(hat_direction(0x02), b"right");
        assert_eq!(input_text(&input(TYPE_BUTTON, 3, 1), b"", b""), b"Button 3");
        assert_eq!(input_text(&input(TYPE_AXIS, 2, 1), b"", b""), b"Axis 2+");
        assert_eq!(input_text(&input(TYPE_AXIS, 2, 0), b"", b""), b"Axis 2-");
        assert_eq!(
            input_text(&input(TYPE_HAT, 0, 0x08), b"", b""),
            b"Hat 0 left"
        );
        assert_eq!(
            input_text(&input(TYPE_KEY, 27, 1), b"Escape", b""),
            b"Key Escape"
        );
        assert_eq!(
            input_text(&input(TYPE_CEC_BUTTON, 0, 1), b"", b"Select"),
            b"CEC-Button Select"
        );
        assert_eq!(
            input_text(&input(TYPE_COUNT, 0, 0), b"", b""),
            b"Input to string error"
        );
    }

    #[test]
    fn mappings_match_and_reverse_axes() {
        let mut config = InputConfig::default();
        assert!(!config.is_configured());
        config.map_input(b"Right", Input::new(0, TYPE_AXIS, 1, 1, true));
        config.map_input(b"b", Input::new(0, TYPE_BUTTON, 2, 1, true));
        config.map_input(b"up", Input::new(0, TYPE_HAT, 0, 1, true));
        config.map_input(b"k", Input::new(DEVICE_KEYBOARD, TYPE_KEY, 42, 1, false));
        assert!(config.is_configured());
        assert_eq!(
            config.get(b"RIGHT"),
            Some(Input::new(0, TYPE_AXIS, 1, 1, true))
        );
        assert_eq!(config.get(b"missing"), None);

        assert!(config.is_mapped_to(b"right", &input(TYPE_AXIS, 1, 1), false));
        assert!(config.is_mapped_to(b"right", &input(TYPE_AXIS, 1, 0), false));
        assert!(!config.is_mapped_to(b"right", &input(TYPE_AXIS, 1, -1), false));
        assert!(config.is_mapped_to(b"right", &input(TYPE_AXIS, 1, -1), true));
        // The left stick does the same as the directions, the right side being the axis reversed
        config.map_input(b"joystick1left", Input::new(0, TYPE_AXIS, 2, 1, true));
        assert!(config.is_mapped_like(b"left", &input(TYPE_AXIS, 2, 1)));
        assert!(!config.is_mapped_like(b"left", &input(TYPE_AXIS, 2, -1)));
        assert!(config.is_mapped_like(b"right", &input(TYPE_AXIS, 2, -1)));
        assert!(!config.is_mapped_like(b"right", &input(TYPE_AXIS, 2, 1)));
        assert!(config.is_mapped_like(b"up", &input(TYPE_HAT, 0, 1 | 4)));
        assert!(!config.is_mapped_like(b"up", &input(TYPE_HAT, 0, 2)));
        // A mapping that is not configured never matches
        assert!(!config.is_mapped_like(b"k", &input(TYPE_KEY, 42, 1)));
        // The names come in the order of their bytes, with their lower-case key
        assert_eq!(config.mapped_to(&input(TYPE_BUTTON, 2, 0)), [b"b".to_vec()]);
        assert_eq!(
            config.mapped_to(&Input::new(0, TYPE_AXIS, 1, 1, false)),
            [b"right".to_vec()]
        );
        config.unmap_input(b"RiGhT");
        assert!(config.is_configured());
        assert_eq!(config.get(b"right"), None);
        config.clear();
        assert!(!config.is_configured());
    }

    #[test]
    fn paths_and_buttons() {
        assert_eq!(
            sort_device_path(b"", b"/dev/input/event1"),
            b"/dev/input/event1"
        );
        assert_eq!(
            sort_device_path(b"/sys/usb1", b"/dev/input/event1"),
            b"/sys/usb1"
        );
        assert_eq!(action_buttons(false, false), (b'b', b'a'));
        assert_eq!(action_buttons(true, false), (b'a', b'b'));
        assert_eq!(action_buttons(false, true), (b'a', b'b'));
        assert_eq!(action_buttons(true, true), (b'b', b'a'));
        assert!(!button_is_a_south(true, false));
        assert!(button_is_a_south(false, true));
        assert!(!button_is_a_south(true, true));
        assert_eq!(fallback_device_path(7, b"GUID"), b"0007@GUID");
        assert_eq!(fallback_device_path(1234, b"X"), b"1234@X");
        assert_eq!(axis_initial_key(3, b"abc"), b"3@abc");
        assert_eq!(DEFAULT_GUN_MAPPINGS[0], (&b"up"[..], 0x105));
        assert_eq!(DEFAULT_GUN_MAPPINGS[5], (&b"select"[..], 0x101));
    }

    #[test]
    fn batteries_and_steps() {
        assert!(battery_target_matches(
            b"/dev/input/event1",
            b"GUID",
            b"x",
            b"/dev/input/event1"
        ));
        assert!(!battery_target_matches(
            b"/dev/input/event1",
            b"GUID",
            b"x",
            b"/dev/input/event2"
        ));
        assert!(battery_target_matches(
            b"/dev/input/event1",
            b"guid",
            b"GUID",
            b""
        ));
        assert!(!battery_target_matches(b"a", b"guid", b"other", b""));
        assert_eq!(
            configured_device_count(&[true, false, true], true, false),
            3
        );
        assert_eq!(configured_device_count(&[], false, true), 1);
        assert_eq!(
            config_load_steps(DEVICE_KEYBOARD),
            [
                ConfigStep::UserExact,
                ConfigStep::SharedExact,
                ConfigStep::KeyboardDefaults,
                ConfigStep::UserApproximate,
                ConfigStep::SharedApproximate
            ]
        );
        assert_eq!(
            config_load_steps(5),
            [
                ConfigStep::UserExact,
                ConfigStep::SharedExact,
                ConfigStep::Batocera,
                ConfigStep::UserApproximate,
                ConfigStep::SharedApproximate
            ]
        );
    }

    struct Keyboard {
        used: Vec<i32>,
        written: i32,
        asked: usize,
    }

    impl KeyboardHost for Keyboard {
        fn is_used(&mut self, key: i32) -> bool {
            self.used.contains(&key)
        }

        fn key_from_scancode(&mut self) -> i32 {
            self.asked += 1;
            self.written
        }
    }

    #[test]
    fn keyboard_keys() {
        let mut host = Keyboard {
            used: vec![10, 20],
            written: 20,
            asked: 0,
        };
        assert_eq!(keyboard_key_id(false, 5, false, &mut host), 5);
        assert_eq!(host.asked, 0);
        assert_eq!(keyboard_key_id(true, 10, false, &mut host), 10);
        assert_eq!(host.asked, 0);
        assert_eq!(keyboard_key_id(true, 5, true, &mut host), 13);
        assert_eq!(host.asked, 0);
        assert_eq!(keyboard_key_id(true, 5, false, &mut host), 20);
        assert_eq!(host.asked, 1);
        host.written = 99;
        assert_eq!(keyboard_key_id(true, 5, false, &mut host), 5);
    }

    #[test]
    fn cec_names() {
        assert_eq!(cec_alert_string(0), b"Service-Device");
        assert_eq!(cec_alert_string(5), b"TV-Poll-Failed");
        assert_eq!(cec_alert_string(6), b"Unknown");
        assert_eq!(cec_opcode_string(0x82), b"Active-Source");
        assert_eq!(cec_opcode_string(0xFD), b"None");
        assert_eq!(cec_opcode_string(0x0001), b"Unknown");
        assert_eq!(cec_key_code_string(0), b"Select");
        assert_eq!(cec_key_code_string(0x72), b"F2-Red");
        assert_eq!(cec_key_code_string(0x96), b"AN-Channels-List");
        assert_eq!(cec_key_code_string(0xFF), b"Unknown");
        assert_eq!(multi_state_button_name(b"OK", b"b", b"a"), b"b");
        assert_eq!(multi_state_button_name(b"BACK", b"b", b"a"), b"a");
        assert_eq!(multi_state_button_name(b"start", b"b", b"a"), b"start");
    }

    #[test]
    fn power_saver_state() {
        let mut saver = PowerSaver::default();
        assert_eq!(saver.get_mode(), -1);
        assert_eq!(saver.get_timeout(), 40);
        assert!(!saver.wants_refresh_event());
        // init: setState(true) then updateMode
        assert!(saver.set_state(true, true));
        assert!(saver.get_state() && saver.wants_refresh_event());
        saver.update_mode(b"enhanced", b"random video", 60_000, 30_000, 9_000);
        assert_eq!(saver.get_mode(), 3000);
        assert_eq!(saver.get_timeout(), 57_000);
        // pushing the event marks it, even if SDL refuses afterwards the host only marks on success
        saver.mark_pushed();
        assert!(!saver.wants_refresh_event());
        saver.reset_refresh_event();
        assert!(saver.wants_refresh_event());

        // A screensaver switches to the wakeup timeout; below the mode it disables the saver
        assert!(!saver.running_screen_saver(true)); // wakeup = 27_000, not below 3000
        assert!(saver.is_screen_saver_active());
        assert_eq!(saver.get_timeout(), 27_000);
        assert!(!saver.running_screen_saver(false));
        assert_eq!(saver.get_timeout(), 57_000);

        let mut instant = PowerSaver::default();
        instant.update_mode(b"instant", b"dim", 0, 0, 0);
        assert_eq!(instant.get_mode(), 200);
        // wakeup = -1 < 200: the screensaver toggles the state
        assert!(instant.running_screen_saver(true));
        // The host calls setState(!true)
        assert!(!instant.set_state(false, true));
        assert!(!instant.get_state());
        assert!(instant.running_screen_saver(false));
        assert!(instant.set_state(true, true));
        assert!(instant.get_state());
        assert_eq!(instant.get_timeout(), -1);

        // Pauses and locks
        let mut locked = PowerSaver::default();
        locked.set_state(true, true);
        locked.pause();
        assert!(!locked.get_state());
        assert!(locked.resume(true));
        assert!(locked.get_state());
        locked.pause();
        locked.pause();
        assert!(!locked.lock(true, true));
        assert!(!locked.get_state());
        assert!(!locked.resume(true));
        assert!(!locked.get_state());
        assert!(locked.resume(true));
        assert!(locked.get_state());
        locked.lock(false, true);
        assert!(!locked.get_state());
        // A disabled setting never turns the saver on
        assert!(!locked.set_state(true, false));
        assert!(!locked.get_state());
        assert!(!locked.set_state(false, false));
        locked.pause();
        assert!(!locked.resume(false));
        assert!(!locked.get_state());
    }
}
