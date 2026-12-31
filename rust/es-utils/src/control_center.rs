//! What the control center decides without its window or SDL: the debounce of the chord, the axis that is held and
//! the save state features that are offered.

use crate::panel_states::saves_with_hotkey;

/// The debounce of the hotkey chord: two polls in a row, then wait for the buttons to be released.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct PollState {
    pub pressed_polls: i32,
    pub ignore_until_release: bool,
}

impl PollState {
    /// Returns whether the panel opens now.
    pub fn poll(&mut self, pressed: bool) -> bool {
        if self.ignore_until_release {
            // the chord is still held after the menu closed: wait for the player to let go
            if !pressed {
                self.ignore_until_release = false;
            }
            return false;
        }
        self.pressed_polls = pressed_polls(self.pressed_polls, pressed);
        if self.pressed_polls < 2 {
            return false;
        }
        self.pressed_polls = 0;
        self.ignore_until_release = true;
        true
    }
}

/// The number of polls in a row where the chord was pressed.
pub fn pressed_polls(current: i32, pressed: bool) -> i32 {
    if pressed {
        current.wrapping_add(1)
    } else {
        0
    }
}

/// An axis is held when it left its place at rest, which is an end for the triggers.
pub fn axis_held(value: i16, rest: i16) -> bool {
    (i32::from(value) - i32::from(rest)).abs() > 16000
}

/// Which save state features the panel offers for an emulator.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SaveStateOptions {
    pub available: bool,
    pub creatable: bool,
    pub via_hotkey: bool,
}

pub fn save_state_options(
    emulator: &[u8],
    has_save_button: bool,
    repository_enabled: bool,
) -> SaveStateOptions {
    let via_hotkey = saves_with_hotkey(emulator) && has_save_button;
    let is_melonds = emulator == b"melonds";
    SaveStateOptions {
        available: is_melonds || via_hotkey || repository_enabled,
        creatable: is_melonds,
        via_hotkey,
    }
}

/// Whether a save state is listed in the panel.
pub fn state_listed(
    slot: i32,
    slot_valid: bool,
    config_emulator: &[u8],
    config_active: bool,
) -> bool {
    slot_valid && slot >= -1 && (config_emulator.is_empty() || config_active)
}

/// Whether a state is the automatic one rather than a numbered slot.
pub fn is_auto_slot(slot: i32) -> bool {
    slot == -1
}

/// Whether a melonDS slot is one of the eight shortcuts.
pub fn melonds_slot_valid(slot: i32) -> bool {
    (1..=8).contains(&slot)
}

/// The poll of the hotkey+start chord that closes a game: two polls in a row.
pub fn exit_poll(polls: &mut i32, pressed: bool) -> bool {
    *polls = pressed_polls(*polls, pressed);
    *polls >= 2
}

/// Whether the panel reads the memory again. The timer is counted in milliseconds.
pub fn refresh_due(timer: &mut i32, delta: i32) -> bool {
    *timer = timer.wrapping_add(delta);
    if *timer < 1000 {
        return false;
    }
    *timer = 0;
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn chord_debounce() {
        let mut state = PollState::default();
        assert!(!state.poll(false));
        assert!(!state.poll(true));
        assert_eq!(state.pressed_polls, 1);
        assert!(!state.poll(false));
        assert_eq!(state.pressed_polls, 0);
        assert!(!state.poll(true));
        assert!(state.poll(true));
        assert_eq!(state.pressed_polls, 0);
        assert!(state.ignore_until_release);
        assert!(!state.poll(true));
        assert!(state.ignore_until_release);
        assert!(!state.poll(false));
        assert!(!state.ignore_until_release);
        assert!(!state.poll(true));
        assert!(state.poll(true));
    }

    #[test]
    fn exit_watcher_debounce() {
        let mut count = 0;
        count = pressed_polls(count, true);
        assert_eq!(count, 1);
        count = pressed_polls(count, true);
        assert_eq!(count, 2);
        count = pressed_polls(count, false);
        assert_eq!(count, 0);
        count = pressed_polls(count, true);
        assert_eq!(count, 1);
    }

    #[test]
    fn axis_held_at_its_ends() {
        assert!(!axis_held(0, 0));
        assert!(!axis_held(16000, 0));
        assert!(axis_held(16001, 0));
        assert!(!axis_held(-16000, 0));
        assert!(axis_held(-16001, 0));
        assert!(!axis_held(100, 0));
        assert!(axis_held(-32768, 0));
        assert!(axis_held(0, -32768));
        assert!(!axis_held(-16768, -32768));
        assert!(axis_held(-16767, -32768));
        assert!(!axis_held(16100, 100));
        assert!(axis_held(16101, 100));
        assert!(axis_held(32767, -32768));
    }

    #[test]
    fn save_state_features() {
        let melonds = save_state_options(b"melonds", false, false);
        assert_eq!(
            melonds,
            SaveStateOptions {
                available: true,
                creatable: true,
                via_hotkey: false
            }
        );
        let retro = save_state_options(b"pcsx2", true, false);
        assert_eq!(
            retro,
            SaveStateOptions {
                available: true,
                creatable: false,
                via_hotkey: true
            }
        );
        let no_button = save_state_options(b"pcsx2", false, false);
        assert!(!no_button.available && !no_button.via_hotkey && !no_button.creatable);
        let repo = save_state_options(b"unknown", false, true);
        assert!(repo.available && !repo.creatable && !repo.via_hotkey);
    }
    #[test]
    fn listed_states_and_exit_chord() {
        assert!(state_listed(0, true, b"", false));
        assert!(state_listed(-1, true, b"pcsx2", true));
        assert!(!state_listed(-2, true, b"", true));
        assert!(!state_listed(0, false, b"", true));
        assert!(!state_listed(0, true, b"pcsx2", false));
        assert!(is_auto_slot(-1) && !is_auto_slot(0));
        assert!(melonds_slot_valid(1) && melonds_slot_valid(8));
        assert!(!melonds_slot_valid(0) && !melonds_slot_valid(9));
        let mut polls = 0;
        assert!(!exit_poll(&mut polls, true));
        assert!(exit_poll(&mut polls, true));
        assert!(!exit_poll(&mut polls, false));
        assert!(!exit_poll(&mut polls, true));
    }
    #[test]
    fn memory_refresh_timer() {
        let mut timer = 0;
        assert!(!refresh_due(&mut timer, 999));
        assert_eq!(timer, 999);
        assert!(refresh_due(&mut timer, 1));
        assert_eq!(timer, 0);
        assert!(refresh_due(&mut timer, 1500));
        assert_eq!(timer, 0);
        assert!(!refresh_due(&mut timer, 0));
    }
}
