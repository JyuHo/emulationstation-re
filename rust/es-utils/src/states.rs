//! The saved states of the games: what the name of a file tells, and the numbers of the slots.

use crate::numbers::to_integer;
use crate::state_names::{read, replace_game, replace_slot};

/// The names of the files of an emulator, from its layout. The patterns are the ones of `state_names`.
#[derive(Clone, Copy, Default)]
pub struct Patterns<'a> {
    pub file: &'a [u8],
    pub image: &'a [u8],
    /// Empty if the emulator has no automatic state, as well as its image.
    pub autosave_file: &'a [u8],
    pub autosave_image: &'a [u8],
    /// The places of the game, of the slot and of what else there is among the parts of `file`. 0 is none.
    pub rom_group: i32,
    pub slot_group: i32,
    pub extra_group: i32,
}

/// The file of a state.
#[derive(Debug, PartialEq, Eq)]
pub struct State<'a> {
    /// How the emulator names the game.
    pub game: &'a [u8],
    /// The checksum that PCSX2 adds.
    pub extra: &'a [u8],
    /// None for the automatic one.
    pub slot: Option<i32>,
    /// The patterns of its files, where only the slot is left to replace.
    pub file_pattern: Vec<u8>,
    pub image_pattern: Vec<u8>,
    /// The name of its image, in the same folder. Empty if there is none.
    pub image: Vec<u8>,
}

impl<'a> State<'a> {
    /// None if it is not the file of a state.
    pub fn read(patterns: &Patterns, name: &'a [u8]) -> Option<Self> {
        let slot = read_slot(patterns, name).filter(|(game, ..)| !game.is_empty());
        let (game, extra, slot) = match slot {
            Some((game, extra, slot)) => (game, extra, Some(slot)),
            None => (read_autosave(patterns, name)?, &b""[..], None),
        };
        let (own_file, own_image) = match slot {
            Some(_) => (patterns.file, patterns.image),
            None => (patterns.autosave_file, patterns.autosave_image),
        };
        let image = replace_slot(&replace_game(own_image, game, extra), slot);
        Some(State {
            game,
            extra,
            slot,
            file_pattern: replace_game(own_or(own_file, patterns.file), game, extra),
            image_pattern: replace_game(own_or(own_image, patterns.image), game, extra),
            image,
        })
    }
}

fn own_or<'a>(own: &'a [u8], other: &'a [u8]) -> &'a [u8] {
    if own.is_empty() {
        other
    } else {
        own
    }
}

/// The game, what else there is, and the slot.
fn read_slot<'a>(patterns: &Patterns, name: &'a [u8]) -> Option<(&'a [u8], &'a [u8], i32)> {
    if patterns.file.is_empty() {
        return None;
    }
    let parts = read(patterns.file, name)?;
    let part = |place: i32| parts.get(usize::try_from(place).ok()?).copied();
    let extra = part(patterns.extra_group).filter(|_| patterns.extra_group > 0);
    let slot = to_integer(part(patterns.slot_group)?);
    Some((part(patterns.rom_group)?, extra.unwrap_or_default(), slot))
}

fn read_autosave<'a>(patterns: &Patterns, name: &'a [u8]) -> Option<&'a [u8]> {
    if patterns.autosave_file.is_empty() {
        return None;
    }
    let parts = read(patterns.autosave_file, name)?;
    parts.get(1).copied().filter(|game| !game.is_empty())
}

/// The slot after the last one. `None` if there are only automatic states.
pub fn next_slot(slots: &[i32], first: i32) -> Option<i32> {
    if slots.is_empty() {
        return Some(first);
    }
    let slots = slots.iter().filter(|slot| (0..100_000).contains(*slot));
    slots.max().map(|last| last + 1)
}

/// The states to move so that their slots follow each other, with their new slots, in the order to do it. A state only
/// goes to a slot that is free by then: one before the first slot, or that has the slot of another, stays where it is.
pub fn renumber(slots: &[i32], first: i32) -> Vec<(usize, i32)> {
    let mut states: Vec<(usize, i32)> = slots.iter().copied().enumerate().collect();
    states.sort_by_key(|(_, slot)| *slot);
    let mut free = first.max(0);
    states.retain_mut(|(_, slot)| {
        if *slot < free {
            return false;
        }
        let is_moved = *slot != free;
        *slot = free;
        free += 1;
        is_moved
    });
    states
}

/// The slot that `next_slot` gives, or -99 when there is none or save states are disabled.
pub const NO_SLOT: i32 = -99;

pub fn next_free_slot(enabled: bool, slots: &[i32], first: i32) -> i32 {
    if !enabled {
        return NO_SLOT;
    }
    next_slot(slots, first).unwrap_or(NO_SLOT)
}

/// The screenshots of a state: the file beside the state, or the image that its layout names.
pub fn screenshot(
    file: &[u8],
    folder: &[u8],
    image: &[u8],
    exists: impl Fn(&[u8]) -> bool,
) -> Option<Vec<u8>> {
    let beside = [file, b".png"].concat();
    if exists(&beside) {
        return Some(beside);
    }
    if image.is_empty() {
        return None;
    }
    let named = crate::path::combine(folder, image);
    exists(&named).then_some(named)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn retroarch() {
        let patterns = Patterns {
            file: b"{{romfilename}}.state{{slot}}",
            image: b"{{romfilename}}.state{{slot}}.png",
            autosave_file: b"{{romfilename}}.state.auto",
            autosave_image: b"{{romfilename}}.state.auto.png",
            rom_group: 1,
            slot_group: 2,
            extra_group: 0,
        };
        let state = State::read(&patterns, b"Mario.state3").unwrap();
        assert_eq!((state.game, state.slot), (&b"Mario"[..], Some(3)));
        assert_eq!(state.image, b"Mario.state3.png");
        assert_eq!(state.file_pattern, b"Mario.state{{slot}}");
        let state = State::read(&patterns, b"Mario.state.auto").unwrap();
        assert_eq!((state.game, state.slot), (&b"Mario"[..], None));
        assert_eq!(state.image, b"Mario.state.auto.png");
        assert_eq!(State::read(&patterns, b"Mario.srm"), None);
    }

    #[test]
    fn slots() {
        assert_eq!(next_slot(&[], 1), Some(1));
        assert_eq!(next_slot(&[-1], 1), None);
        assert_eq!(next_slot(&[4, -1, 2], 0), Some(5));

        assert_eq!(renumber(&[-1, 5, 2, 0], 0), [(2, 1), (1, 2)]);
        assert_eq!(renumber(&[0, 1, 2], 0), []);
        assert_eq!(renumber(&[3], 1), [(0, 1)]);
    }

    /// Azahar has a quick state in the slot 0, and the others start from 1.
    #[test]
    fn no_state_replaces_another() {
        assert_eq!(renumber(&[0, 1, 2], 1), []);
        assert_eq!(renumber(&[0, 1, 3], 1), [(2, 2)]);
        // two versions of a game
        assert_eq!(renumber(&[1, 1, 2, 4], 1), [(3, 3)]);
    }
    #[test]
    fn capabilities_and_screenshots() {
        assert_eq!(next_free_slot(false, &[], 0), NO_SLOT);
        assert_eq!(next_free_slot(true, &[], 1), 1);
        assert_eq!(next_free_slot(true, &[-1], 1), NO_SLOT);
        let found = screenshot(b"/s/a.state", b"/s", b"a.png", |path| {
            path == b"/s/a.state.png"
        });
        assert_eq!(found.unwrap(), b"/s/a.state.png");
        let found = screenshot(b"/s/a.state", b"/s", b"a.png", |path| path == b"/s/a.png");
        assert_eq!(found.unwrap(), b"/s/a.png");
        assert!(screenshot(b"/s/a.state", b"/s", b"", |_| false).is_none());
        assert!(screenshot(b"/s/a.state", b"/s", b"a.png", |_| false).is_none());
    }
}
