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

/// A game of the NetPlay lobby.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct LobbyGame {
    /// The file is the same as here
    pub is_same_file: bool,
    pub has_core: bool,
}

/// The places of the games: those that are the same file as here first, then those whose core is here.
pub fn lobby(games: &[LobbyGame]) -> Vec<usize> {
    let mut order: Vec<usize> = (0..games.len()).collect();
    order.sort_by_key(|place| (!games[*place].is_same_file, !games[*place].has_core));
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

    #[test]
    fn games() {
        let game = |is_same_file, has_core| LobbyGame {
            is_same_file,
            has_core,
        };
        let games = [
            game(false, true),
            game(true, false),
            game(false, false),
            game(true, true),
            game(false, true),
        ];
        assert_eq!(lobby(&games), [3, 1, 0, 4, 2]);
    }
}
