//! The UI mode of ES (full, kiosk or kid), the passkey that unlocks it and the changes of the setting.

use crate::unicode;
use std::sync::{Mutex, MutexGuard, PoisonError};

/// `InputType` of C++: a direction of a hat.
pub const TYPE_HAT: i32 = 2;

const MODES: [&[u8]; 3] = [b"Full", b"Kiosk", b"Kid"];
const INPUT_VALS: [&[u8]; 8] = [b"up", b"down", b"left", b"right", b"a", b"b", b"x", b"y"];
const UNLOCK_LOG: &[u8] =
    b" UIModeController::listen(): Passkey sequence completed, switching UIMode to full";

/// An input of a pad or of the keyboard, as `Input` of C++.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub struct Input {
    pub device: i32,
    /// `InputType` of C++.
    pub kind: i32,
    pub id: i32,
    pub value: i32,
    pub configured: bool,
}

impl Input {
    fn is_hat(&self) -> bool {
        self.kind == TYPE_HAT
    }
}

/// What the controller asks to the rest of ES: its settings, its log, the disk and the view controller.
pub trait Host {
    /// The setting `UIMode_passkey`, read when the controller is made.
    fn pass_key(&self) -> Vec<u8>;
    /// The setting `UIMode`.
    fn ui_mode_setting(&self) -> Vec<u8>;
    fn debug(&self) -> bool;
    fn force_kiosk(&self) -> bool;
    fn force_kid(&self) -> bool;
    /// `Settings::LoadEmptySystems()`.
    fn load_empty_systems(&self) -> bool;
    /// `Settings::setString("UIMode", mode)`; Settings tells the controller when it changed.
    fn set_ui_mode(&self, mode: &[u8]);
    /// `Settings::saveFile()`.
    fn save_file(&self);
    /// `ViewController::ReloadAndGoToStart()`.
    fn reload_and_go_to_start(&self);
    /// `LOG(LogDebug)`.
    fn log_debug(&self, text: &[u8]);
}

/// The mappings of a device, as `InputConfig` gives them.
pub trait InputConfig {
    /// `InputConfig::isMappedLike`.
    fn is_mapped_like(&self, name: &[u8], input: Input) -> bool;
    /// `InputConfig::getMappedTo`.
    fn mapped_to(&self, input: Input) -> Vec<Vec<u8>>;
    /// `InputConfig::getDeviceName`.
    fn device_name(&self) -> Vec<u8>;
    /// `Input::string()`.
    fn input_text(&self, input: Input) -> Vec<u8>;
}

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

#[derive(Default)]
struct State {
    pass_key_sequence: Vec<u8>,
    pass_key_counter: usize,
    current_ui_mode: Vec<u8>,
    ui_mode_changed: bool,
}

/// The current UI mode, the progress in the passkey sequence and the pending change of the setting.
pub struct UiModeController {
    state: Mutex<State>,
}

impl UiModeController {
    /// Reads the passkey sequence and the current UI mode from the settings.
    pub fn new(host: &impl Host) -> Self {
        let pass_key_sequence = host.pass_key();
        let current_ui_mode = host.ui_mode_setting();
        Self {
            state: Mutex::new(State {
                pass_key_sequence,
                pass_key_counter: 0,
                current_ui_mode,
                ui_mode_changed: false,
            }),
        }
    }

    /// The setting `UIMode` changed. Only that setting matters.
    pub fn on_setting_changed(&self, host: &impl Host, name: &[u8]) {
        if name != b"UIMode" {
            return;
        }
        lock(&self.state).ui_mode_changed = true;
        self.monitor_ui_mode(host);
    }

    /// Checks for a change in the UI mode, and reloads the views when it changed.
    pub fn monitor_ui_mode(&self, host: &impl Host) {
        {
            let mut state = lock(&self.state);
            if !state.ui_mode_changed {
                return;
            }
            state.ui_mode_changed = false;
        }

        let ui_mode = host.ui_mode_setting();
        let changed = {
            let mut state = lock(&self.state);
            if ui_mode == state.current_ui_mode {
                false
            } else {
                state.current_ui_mode = ui_mode;
                true
            }
        };
        if changed {
            host.reload_and_go_to_start();
        }
    }

    /// Reads one input for the passkey sequence. Returns true when the sequence unlocks the UI mode.
    pub fn listen(&self, host: &impl Host, config: &impl InputConfig, input: Input) -> bool {
        if host.debug() {
            self.log_input(host, config, input);
        }

        if host.ui_mode_setting().as_slice() == b"Full" || !is_valid_input(config, input) {
            return false;
        }

        let (sequence, counter) = {
            let state = lock(&self.state);
            (state.pass_key_sequence.clone(), state.pass_key_counter)
        };
        let mut matched = false;
        let mut next = counter;
        for value in INPUT_VALS {
            if config.is_mapped_like(value, input) && sequence.get(counter) == Some(&value[0]) {
                next = counter + 1;
                matched = true;
                break;
            }
        }

        let complete = {
            let mut state = lock(&self.state);
            state.pass_key_counter = if matched { next } else { 0 };
            state.pass_key_counter == state.pass_key_sequence.len()
        };

        if complete {
            self.unlock_ui_mode(host);
            return true;
        }
        false
    }

    /// When the sequence is complete, the UI mode is set back to full and the settings are saved.
    fn unlock_ui_mode(&self, host: &impl Host) {
        host.log_debug(UNLOCK_LOG);
        // No lock is kept while the setting changes: Settings tells us about it before returning.
        host.set_ui_mode(b"Full");
        host.save_file();
        lock(&self.state).pass_key_counter = 0;
    }

    fn log_input(&self, host: &impl Host, config: &impl InputConfig, input: Input) {
        let maps = config.mapped_to(input);
        let mut map_name = Vec::new();
        for name in &maps {
            map_name.extend_from_slice(name);
            map_name.extend_from_slice(b", ");
        }
        let device_name = config.device_name();
        let input_text = config.input_text(input);
        let mut text = b"UIModeController::logInput( ".to_vec();
        text.extend_from_slice(&device_name);
        text.extend_from_slice(b" ):");
        text.extend_from_slice(&input_text);
        text.extend_from_slice(b", isMappedTo= ");
        text.extend_from_slice(&map_name);
        text.extend_from_slice(b", value=");
        text.extend_from_slice(input.value.to_string().as_bytes());
        host.log_debug(&text);
    }

    /// Whether empty systems are loaded: only in the full UI mode.
    pub fn load_empty_systems(&self, host: &impl Host) -> bool {
        self.is_ui_mode_full(host) && host.load_empty_systems()
    }

    pub fn is_ui_mode_full(&self, host: &impl Host) -> bool {
        let mode = lock(&self.state).current_ui_mode.clone();
        mode.as_slice() == b"Full" && !host.force_kiosk() && !host.force_kid()
    }

    pub fn is_ui_mode_kid(&self, host: &impl Host) -> bool {
        let mode = lock(&self.state).current_ui_mode.clone();
        host.force_kid() || (mode.as_slice() == b"Kid" && !host.force_kiosk())
    }

    pub fn is_ui_mode_kiosk(&self, host: &impl Host) -> bool {
        let mode = lock(&self.state).current_ui_mode.clone();
        host.force_kiosk() || (mode.as_slice() == b"Kiosk" && !host.force_kid())
    }

    /// The current passkey as arrows and letters, separated by commas.
    pub fn formatted_pass_key(&self) -> Vec<u8> {
        let sequence = lock(&self.state).pass_key_sequence.clone();
        let mut out = Vec::new();
        for &c in &sequence {
            if !out.is_empty() {
                out.extend_from_slice(b", ");
            }
            match c {
                b'u' => unicode::write_code(0x2191, |piece| out.extend_from_slice(piece)),
                b'd' => unicode::write_code(0x2193, |piece| out.extend_from_slice(piece)),
                b'l' => unicode::write_code(0x2190, |piece| out.extend_from_slice(piece)),
                b'r' => unicode::write_code(0x2192, |piece| out.extend_from_slice(piece)),
                b'a' => out.push(b'A'),
                b'b' => out.push(b'B'),
                b'x' => out.push(b'X'),
                b'y' => out.push(b'Y'),
                _ => {}
            }
        }
        out
    }

    /// The UI modes, in the order of the menu.
    pub fn ui_modes(&self) -> Vec<Vec<u8>> {
        MODES.iter().map(|&mode| mode.to_vec()).collect()
    }

    /// The UI mode that the controller keeps, which follows the setting on its changes.
    pub fn current_ui_mode(&self) -> Vec<u8> {
        lock(&self.state).current_ui_mode.clone()
    }

    /// How many inputs of the passkey sequence were read correctly.
    pub fn pass_key_counter(&self) -> usize {
        lock(&self.state).pass_key_counter
    }
}

fn is_valid_input(config: &impl InputConfig, input: Input) -> bool {
    !(config.mapped_to(input).is_empty() || input.is_hat() || input.value == 0)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};
    use std::rc::{Rc, Weak};

    #[derive(Default)]
    struct FakeHost {
        pass_key: Vec<u8>,
        ui_mode: RefCell<Vec<u8>>,
        debug: Cell<bool>,
        force_kiosk: Cell<bool>,
        force_kid: Cell<bool>,
        load_empty: Cell<bool>,
        events: RefCell<Vec<String>>,
        logs: RefCell<Vec<Vec<u8>>>,
        load_calls: Cell<usize>,
        force_kiosk_calls: Cell<usize>,
        force_kid_calls: Cell<usize>,
        notify: Cell<bool>,
        controller: RefCell<Option<Weak<UiModeController>>>,
    }

    impl FakeHost {
        fn new(pass_key: &[u8], ui_mode: &[u8]) -> Self {
            Self {
                pass_key: pass_key.to_vec(),
                ui_mode: RefCell::new(ui_mode.to_vec()),
                ..Self::default()
            }
        }

        fn event(&self, event: &str) {
            self.events.borrow_mut().push(event.to_owned());
        }
    }

    impl Host for FakeHost {
        fn pass_key(&self) -> Vec<u8> {
            self.pass_key.clone()
        }

        fn ui_mode_setting(&self) -> Vec<u8> {
            self.ui_mode.borrow().clone()
        }

        fn debug(&self) -> bool {
            self.debug.get()
        }

        fn force_kiosk(&self) -> bool {
            self.force_kiosk_calls.set(self.force_kiosk_calls.get() + 1);
            self.force_kiosk.get()
        }

        fn force_kid(&self) -> bool {
            self.force_kid_calls.set(self.force_kid_calls.get() + 1);
            self.force_kid.get()
        }

        fn load_empty_systems(&self) -> bool {
            self.load_calls.set(self.load_calls.get() + 1);
            self.load_empty.get()
        }

        fn set_ui_mode(&self, mode: &[u8]) {
            self.event("set");
            let changed = {
                let mut current = self.ui_mode.borrow_mut();
                if current.as_slice() == mode {
                    false
                } else {
                    *current = mode.to_vec();
                    true
                }
            };
            if changed && self.notify.get() {
                if let Some(controller) = self.controller.borrow().as_ref().and_then(Weak::upgrade)
                {
                    controller.on_setting_changed(self, b"UIMode");
                }
            }
        }

        fn save_file(&self) {
            self.event("save");
        }

        fn reload_and_go_to_start(&self) {
            self.event("reload");
        }

        fn log_debug(&self, text: &[u8]) {
            self.event("log");
            self.logs.borrow_mut().push(text.to_vec());
        }
    }

    struct FakeInputs {
        mappings: Vec<(Vec<u8>, Input)>,
        device: Vec<u8>,
    }

    impl FakeInputs {
        fn new() -> Self {
            Self {
                mappings: Vec::new(),
                device: b"pad".to_vec(),
            }
        }

        fn map(&mut self, name: &[u8], input: Input) {
            self.mappings.push((name.to_vec(), input));
        }
    }

    impl InputConfig for FakeInputs {
        fn is_mapped_like(&self, name: &[u8], input: Input) -> bool {
            self.mappings
                .iter()
                .any(|(mapped, candidate)| mapped.as_slice() == name && *candidate == input)
        }

        fn mapped_to(&self, input: Input) -> Vec<Vec<u8>> {
            self.mappings
                .iter()
                .filter(|(_, candidate)| *candidate == input)
                .map(|(name, _)| name.clone())
                .collect()
        }

        fn device_name(&self) -> Vec<u8> {
            self.device.clone()
        }

        fn input_text(&self, input: Input) -> Vec<u8> {
            format!("Button {}", input.id).into_bytes()
        }
    }

    fn button(id: i32) -> Input {
        Input {
            device: 0,
            kind: 1,
            id,
            value: 1,
            configured: true,
        }
    }

    fn passkey_inputs() -> FakeInputs {
        let mut inputs = FakeInputs::new();
        for (id, name) in [
            b"up".as_slice(),
            b"down",
            b"left",
            b"right",
            b"a",
            b"b",
            b"x",
            b"y",
        ]
        .into_iter()
        .enumerate()
        {
            inputs.map(name, button(id as i32));
        }
        inputs
    }

    fn input_for(letter: u8) -> Option<Input> {
        let index = match letter {
            b'u' => 0,
            b'd' => 1,
            b'l' => 2,
            b'r' => 3,
            b'a' => 4,
            b'b' => 5,
            b'x' => 6,
            b'y' => 7,
            _ => return None,
        };
        Some(button(index))
    }

    fn controller_with_listener(host: &Rc<FakeHost>) -> Rc<UiModeController> {
        let controller = Rc::new(UiModeController::new(host.as_ref()));
        *host.controller.borrow_mut() = Some(Rc::downgrade(&controller));
        controller
    }

    #[test]
    fn formats_passkey_with_arrows_and_letters() {
        let host = FakeHost::new(b"uuddlrlrba", b"Full");
        let controller = UiModeController::new(&host);
        assert_eq!(
            String::from_utf8(controller.formatted_pass_key()).unwrap(),
            "↑, ↑, ↓, ↓, ←, →, ←, →, B, A"
        );

        let host = FakeHost::new(b"", b"Full");
        assert!(UiModeController::new(&host).formatted_pass_key().is_empty());

        let host = FakeHost::new(b"zua?", b"Full");
        assert_eq!(
            String::from_utf8(UiModeController::new(&host).formatted_pass_key()).unwrap(),
            "↑, A, "
        );

        let host = FakeHost::new(b"UA\xc3\xa9u", b"Full");
        assert_eq!(
            String::from_utf8(UiModeController::new(&host).formatted_pass_key()).unwrap(),
            "↑"
        );
    }

    #[test]
    fn reads_the_initial_settings_and_lists_the_modes() {
        let host = FakeHost::new(b"aaaba", b"Kid");
        let controller = UiModeController::new(&host);
        assert_eq!(controller.current_ui_mode(), b"Kid");
        assert_eq!(controller.pass_key_counter(), 0);
        assert_eq!(
            controller.ui_modes(),
            vec![b"Full".to_vec(), b"Kiosk".to_vec(), b"Kid".to_vec()]
        );
    }

    #[test]
    fn unlock_sets_full_reloads_before_saving_and_resets() {
        let host = Rc::new(FakeHost::new(b"ab", b"Kid"));
        host.notify.set(true);
        let controller = controller_with_listener(&host);
        let inputs = passkey_inputs();

        assert!(!controller.listen(host.as_ref(), &inputs, button(4)));
        assert_eq!(controller.pass_key_counter(), 1);
        assert!(host.events.borrow().is_empty());

        assert!(controller.listen(host.as_ref(), &inputs, button(5)));
        assert_eq!(
            host.events.borrow().as_slice(),
            ["log", "set", "reload", "save"]
        );
        assert_eq!(host.logs.borrow().as_slice(), [UNLOCK_LOG]);
        assert_eq!(host.ui_mode_setting(), b"Full");
        assert_eq!(controller.current_ui_mode(), b"Full");
        assert_eq!(controller.pass_key_counter(), 0);
        assert!(controller.is_ui_mode_full(host.as_ref()));
        assert!(!controller.is_ui_mode_kid(host.as_ref()));
        assert!(!controller.is_ui_mode_kiosk(host.as_ref()));

        host.events.borrow_mut().clear();
        host.logs.borrow_mut().clear();
        assert!(!controller.listen(host.as_ref(), &inputs, button(0)));
        assert!(host.events.borrow().is_empty());
    }

    #[test]
    fn wrong_and_invalid_inputs_keep_or_reset_the_counter() {
        let host = FakeHost::new(b"ua", b"Kid");
        let controller = UiModeController::new(&host);
        let mut inputs = passkey_inputs(); // mappings are added for the invalid inputs below
        let hat = Input {
            kind: TYPE_HAT,
            value: 1,
            ..button(20)
        };
        inputs.map(b"up", hat);
        let released = Input {
            value: 0,
            ..button(21)
        };
        inputs.map(b"up", released);

        // Invalid inputs leave the progress alone
        assert!(!controller.listen(&host, &inputs, button(9)));
        assert_eq!(controller.pass_key_counter(), 0);
        assert!(!controller.listen(&host, &inputs, button(4)));
        assert_eq!(controller.pass_key_counter(), 0);
        assert!(!controller.listen(&host, &inputs, button(0)));
        assert_eq!(controller.pass_key_counter(), 1);
        assert!(!controller.listen(&host, &inputs, hat));
        assert_eq!(controller.pass_key_counter(), 1);
        assert!(!controller.listen(&host, &inputs, released));
        assert_eq!(controller.pass_key_counter(), 1);

        // A valid input that does not match starts the sequence over
        assert!(!controller.listen(&host, &inputs, button(5)));
        assert_eq!(controller.pass_key_counter(), 0);
        assert!(!controller.listen(&host, &inputs, button(0)));
        assert_eq!(controller.pass_key_counter(), 1);
        assert!(controller.listen(&host, &inputs, button(4)));
        assert_eq!(controller.pass_key_counter(), 0);
        assert_eq!(host.ui_mode_setting(), b"Full");
    }

    #[test]
    fn logs_the_input_in_debug_before_checking_full() {
        let host = FakeHost::new(b"u", b"Kid");
        host.debug.set(true);
        let controller = UiModeController::new(&host);
        let mut sorted = FakeInputs::new();
        sorted.device = b"pad x".to_vec();
        sorted.map(b"a", button(0));
        sorted.map(b"up", button(0));

        assert!(controller.listen(&host, &sorted, button(0)));
        let logs = host.logs.borrow();
        assert_eq!(logs.len(), 2);
        assert_eq!(
            String::from_utf8(logs[0].clone()).unwrap(),
            "UIModeController::logInput( pad x ):Button 0, isMappedTo= a, up, , value=1"
        );
        assert_eq!(logs[1], UNLOCK_LOG);
        drop(logs);

        // A full UI mode still logs the input, then ignores it
        let full_host = FakeHost::new(b"u", b"Full");
        full_host.debug.set(true);
        let full = UiModeController::new(&full_host);
        assert!(!full.listen(&full_host, &sorted, button(0)));
        assert_eq!(full_host.logs.borrow().len(), 1);
        assert!(full_host.logs.borrow()[0].starts_with(b"UIModeController::logInput("));
    }

    #[test]
    fn setting_changes_reload_only_when_the_mode_changes() {
        let host = FakeHost::new(b"a", b"Kid");
        let controller = UiModeController::new(&host);

        controller.monitor_ui_mode(&host);
        controller.on_setting_changed(&host, b"Debug");
        assert!(host.events.borrow().is_empty());

        *host.ui_mode.borrow_mut() = b"Kiosk".to_vec();
        controller.on_setting_changed(&host, b"Debug");
        assert!(host.events.borrow().is_empty());
        assert_eq!(controller.current_ui_mode(), b"Kid");

        controller.on_setting_changed(&host, b"UIMode");
        assert_eq!(host.events.borrow().as_slice(), ["reload"]);
        assert_eq!(controller.current_ui_mode(), b"Kiosk");

        host.events.borrow_mut().clear();
        controller.on_setting_changed(&host, b"UIMode");
        assert!(host.events.borrow().is_empty());

        *host.ui_mode.borrow_mut() = b"Full".to_vec();
        controller.on_setting_changed(&host, b"UIMode");
        assert_eq!(host.events.borrow().as_slice(), ["reload"]);
        assert_eq!(controller.current_ui_mode(), b"Full");

        host.events.borrow_mut().clear();
        controller.monitor_ui_mode(&host);
        assert!(host.events.borrow().is_empty());
    }

    #[test]
    fn modes_follow_the_force_settings() {
        for mode in [b"Full".as_slice(), b"Kiosk", b"Kid", b"Basic", b""] {
            for force_kiosk in [false, true] {
                for force_kid in [false, true] {
                    let host = FakeHost::new(b"a", mode);
                    host.force_kiosk.set(force_kiosk);
                    host.force_kid.set(force_kid);
                    let controller = UiModeController::new(&host);
                    assert_eq!(
                        controller.is_ui_mode_full(&host),
                        mode == b"Full" && !force_kiosk && !force_kid
                    );
                    assert_eq!(
                        controller.is_ui_mode_kid(&host),
                        force_kid || (mode == b"Kid" && !force_kiosk)
                    );
                    assert_eq!(
                        controller.is_ui_mode_kiosk(&host),
                        force_kiosk || (mode == b"Kiosk" && !force_kid)
                    );
                }
            }
        }
    }

    #[test]
    fn mode_checks_short_circuit_like_the_cpp() {
        let host = FakeHost::new(b"a", b"Kid");
        let controller = UiModeController::new(&host);

        assert!(!controller.is_ui_mode_full(&host));
        assert_eq!(host.force_kiosk_calls.get(), 0);
        assert_eq!(host.force_kid_calls.get(), 0);

        host.force_kiosk_calls.set(0);
        host.force_kid_calls.set(0);
        assert!(controller.is_ui_mode_kid(&host));
        assert_eq!(host.force_kid_calls.get(), 1);
        assert_eq!(host.force_kiosk_calls.get(), 1);

        host.force_kiosk_calls.set(0);
        host.force_kid_calls.set(0);
        assert!(!controller.is_ui_mode_kiosk(&host));
        assert_eq!(host.force_kiosk_calls.get(), 1);
        assert_eq!(host.force_kid_calls.get(), 0);
    }

    #[test]
    fn empty_systems_are_loaded_only_in_full_without_force() {
        let host = FakeHost::new(b"a", b"Kid");
        host.load_empty.set(true);
        let controller = UiModeController::new(&host);
        assert!(!controller.load_empty_systems(&host));
        assert_eq!(host.load_calls.get(), 0);

        let host = FakeHost::new(b"a", b"Full");
        host.force_kiosk.set(true);
        host.load_empty.set(true);
        let controller = UiModeController::new(&host);
        assert!(!controller.load_empty_systems(&host));
        assert_eq!(host.load_calls.get(), 0);

        host.force_kiosk.set(false);
        host.load_empty.set(false);
        assert!(!controller.load_empty_systems(&host));
        assert_eq!(host.load_calls.get(), 1);
        host.load_empty.set(true);
        assert!(controller.load_empty_systems(&host));
        assert_eq!(host.load_calls.get(), 2);
    }

    #[test]
    fn empty_passkey_unlocks_on_any_valid_input() {
        let host = Rc::new(FakeHost::new(b"", b"Kid"));
        host.notify.set(true);
        let controller = controller_with_listener(&host);
        let inputs = passkey_inputs();

        assert!(!controller.listen(host.as_ref(), &inputs, button(9)));
        assert!(host.events.borrow().is_empty());
        assert_eq!(host.ui_mode_setting(), b"Kid");

        assert!(controller.listen(host.as_ref(), &inputs, button(0)));
        assert_eq!(host.ui_mode_setting(), b"Full");
        assert_eq!(controller.current_ui_mode(), b"Full");
        assert_eq!(
            host.events.borrow().as_slice(),
            ["log", "set", "reload", "save"]
        );
    }

    #[test]
    fn unknown_or_upper_case_passkey_letters_never_match() {
        let host = FakeHost::new(b"uzU", b"Kid");
        let controller = UiModeController::new(&host);
        let inputs = passkey_inputs();

        assert!(!controller.listen(&host, &inputs, button(0)));
        assert_eq!(controller.pass_key_counter(), 1);
        // No input matches 'z': any valid input resets the progress
        assert!(!controller.listen(&host, &inputs, button(4)));
        assert_eq!(controller.pass_key_counter(), 0);
        assert!(!controller.listen(&host, &inputs, button(0)));
        assert_eq!(controller.pass_key_counter(), 1);
        assert!(!controller.listen(&host, &inputs, button(2)));
        assert_eq!(controller.pass_key_counter(), 0);
        for letter in [b'a', b'b', b'x', b'y'] {
            assert!(!controller.listen(&host, &inputs, input_for(letter).unwrap()));
            assert_eq!(controller.pass_key_counter(), 0);
        }
        assert_eq!(host.ui_mode_setting(), b"Kid");
    }
}
