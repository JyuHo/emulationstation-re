//! The order of the lists that have several rules.

use std::cmp::Reverse;

/// A save state, in the window that shows them all.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct SaveState {
    /// In seconds
    pub date: i64,
    pub slot: i32,
    /// 0 for the emulator that is used, then one number for each of the others
    pub emulator: i32,
    /// Sorted by date, else by slot
    pub is_incremental: bool,
}

/// The places of the states in the list, in their order: one emulator after the other, the newest state first.
pub fn save_states(states: &[SaveState]) -> Vec<usize> {
    let mut order: Vec<usize> = (0..states.len()).collect();
    order.sort_by_key(|place| {
        let state = &states[*place];
        let date = if state.is_incremental { state.date } else { 0 };
        (
            state.emulator,
            !state.is_incremental,
            Reverse(date),
            state.slot,
        )
    });
    order
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn states() {
        let state = |emulator, is_incremental, date, slot| SaveState {
            date,
            slot,
            emulator,
            is_incremental,
        };
        let states = [
            state(1, true, 9, 1),
            state(0, true, 1, 5),
            state(0, true, 2, 9),
            state(0, true, 2, 8),
            state(2, false, 1, 7),
            state(2, false, 5, 9),
            state(2, false, 3, -1),
        ];
        assert_eq!(save_states(&states), [3, 2, 1, 0, 6, 4, 5]);
    }
}
