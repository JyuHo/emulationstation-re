//! The window of the save states of a game: its tiles, and their order.

use std::cmp::Reverse;

#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct SaveState {
    /// In seconds
    pub date: i64,
    /// `AUTO` for the one that the emulator makes when it closes
    pub slot: i32,
    /// 0 for the emulator that is used, then one number for each of the others
    pub emulator: i32,
    /// Each save goes to a new slot: only its date is shown
    pub is_incremental: bool,
}

const AUTO: i32 = -1;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    NewGame,
    /// Starts the game, that makes an automatic state when it closes
    NewAutoSave,
    AutoSave,
    Dated,
    Slot,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Tile {
    pub kind: Kind,
    /// Of the state, for the last three kinds
    pub place: usize,
}

/// The tiles: a new game first, then one emulator after the other, the newest state first.
/// `has_auto_save` when the game makes an automatic state.
pub fn tiles(states: &[SaveState], has_auto_save: bool) -> Vec<Tile> {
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

    let new = |kind| Tile { kind, place: 0 };
    let mut tiles = vec![new(Kind::NewGame)];
    if has_auto_save && states.iter().all(|state| state.slot != AUTO) {
        tiles.push(new(Kind::NewAutoSave));
    }
    tiles.extend(order.into_iter().map(|place| {
        let state = &states[place];
        let kind = match state.slot {
            AUTO => Kind::AutoSave,
            _ if state.is_incremental => Kind::Dated,
            _ => Kind::Slot,
        };
        Tile { kind, place }
    }));
    tiles
}

/// What a tile says of the emulator of its state, when it is not the one that is used.
pub fn emulator_name(emulator: &[u8], core: &[u8]) -> Vec<u8> {
    if core.is_empty() || core == emulator {
        emulator.into()
    } else {
        [emulator, b": ", core].concat()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn state(emulator: i32, is_incremental: bool, date: i64, slot: i32) -> SaveState {
        SaveState {
            date,
            slot,
            emulator,
            is_incremental,
        }
    }

    #[test]
    fn the_emulator_that_is_used_comes_first() {
        let states = [
            state(1, true, 9, 1),
            state(0, true, 1, 5),
            state(0, true, 2, 9),
            state(0, true, 2, 8),
            state(2, false, 1, 7),
            state(2, false, 5, 9),
            state(2, false, 3, -1),
        ];
        let tiles = tiles(&states, true);
        assert_eq!(tiles[0].kind, Kind::NewGame);
        let places: Vec<_> = tiles[1..].iter().map(|tile| tile.place).collect();
        assert_eq!(places, [3, 2, 1, 0, 6, 4, 5]);
        let kinds: Vec<_> = tiles[4..].iter().map(|tile| tile.kind).collect();
        assert_eq!(kinds, [Kind::Dated, Kind::AutoSave, Kind::Slot, Kind::Slot]);
    }

    #[test]
    fn an_automatic_state_can_be_started() {
        let kinds = |states: &[SaveState], has_auto_save| -> Vec<Kind> {
            let tiles = tiles(states, has_auto_save);
            tiles.iter().map(|tile| tile.kind).collect()
        };
        assert_eq!(kinds(&[], true), [Kind::NewGame, Kind::NewAutoSave]);
        assert_eq!(kinds(&[], false), [Kind::NewGame]);
        let auto = [state(0, true, 1, AUTO)];
        assert_eq!(kinds(&auto, true), [Kind::NewGame, Kind::AutoSave]);
    }

    #[test]
    fn a_core_can_have_the_name_of_its_emulator() {
        assert_eq!(emulator_name(b"libretro", b"snes9x"), b"libretro: snes9x");
        assert_eq!(emulator_name(b"ppsspp", b"ppsspp"), b"ppsspp");
        assert_eq!(emulator_name(b"pcsx2", b""), b"pcsx2");
    }
}
