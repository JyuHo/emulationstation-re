//! Viewing times of the RomM games: the selected game is kept so that the media cache planner keeps its medias, and the
//! small text file survives restarts. It is written atomically when the viewed times change.

use crate::os::OsStrExt;
use crate::replace::{replace, Kind};
use std::collections::BTreeMap;
use std::ffi::OsStr;
use std::fs;
use std::path::Path;
use std::sync::{Mutex, MutexGuard, PoisonError};

#[derive(Default)]
struct State {
    file: Vec<u8>,
    viewed: BTreeMap<i32, i64>,
    changed: bool,
}

static STATE: Mutex<Option<State>> = Mutex::new(None);

fn state() -> MutexGuard<'static, Option<State>> {
    STATE.lock().unwrap_or_else(PoisonError::into_inner)
}

fn is_space(byte: u8) -> bool {
    matches!(byte, b' ' | b'\t' | b'\n' | b'\r' | 0x0B | 0x0C)
}

fn number(input: &[u8]) -> Option<(i64, &[u8])> {
    let mut rest = input;
    while rest.first().is_some_and(|byte| is_space(*byte)) {
        rest = &rest[1..];
    }
    let negative = match rest.first() {
        Some(b'-') => {
            rest = &rest[1..];
            true
        }
        Some(b'+') => {
            rest = &rest[1..];
            false
        }
        _ => false,
    };
    let start = rest;
    let mut value = 0i64;
    while let Some(byte @ b'0'..=b'9') = rest.first() {
        value = value
            .saturating_mul(10)
            .saturating_add(i64::from(byte - b'0'));
        rest = &rest[1..];
    }
    if rest.len() == start.len() {
        return None;
    }
    Some((if negative { -value } else { value }, rest))
}

/// Reads the lines `"<rom id> <seconds>"`; other lines are skipped.
pub fn parse(data: &[u8]) -> BTreeMap<i32, i64> {
    let mut viewed = BTreeMap::new();
    for line in data.split(|byte| *byte == b'\n') {
        if line.is_empty() {
            continue;
        }
        let line = crate::text::until_zero(line);
        let Some((id, rest)) = number(line) else {
            continue;
        };
        let Some((when, _)) = number(rest) else {
            continue;
        };
        let id = id as i32;
        if id > 0 {
            viewed.insert(id, when);
        }
    }
    viewed
}

pub fn format(viewed: &BTreeMap<i32, i64>) -> Vec<u8> {
    let mut text = Vec::new();
    for (id, when) in viewed {
        text.extend_from_slice(format!("{id} {when}\n").as_bytes());
    }
    text
}

pub fn note(rom_id: i32, when: i64) {
    if rom_id <= 0 {
        return;
    }
    let mut guard = state();
    let state = guard.get_or_insert_with(Default::default);
    state.viewed.insert(rom_id, when);
    state.changed = true;
}

pub fn last(rom_id: i32) -> i64 {
    state()
        .as_ref()
        .and_then(|state| state.viewed.get(&rom_id))
        .copied()
        .unwrap_or(0)
}

pub fn load(file: &[u8]) {
    let mut guard = state();
    let state = guard.get_or_insert_with(Default::default);
    if state.file == file {
        return;
    }
    let data = fs::read(Path::new(OsStr::from_bytes(file))).unwrap_or_default();
    *state = State {
        file: file.to_vec(),
        viewed: parse(&data),
        changed: false,
    };
}

pub fn save() -> bool {
    let mut guard = state();
    let Some(state) = guard.as_mut() else {
        return false;
    };
    if !state.changed || state.file.is_empty() {
        return false;
    }
    let text = format(&state.viewed);
    let path = Path::new(OsStr::from_bytes(&state.file));
    if let Some(parent) = path.parent() {
        let _ = fs::create_dir_all(parent);
    }
    let is_saved = replace(path, &text, Kind::Usual).is_ok();
    state.changed = false;
    is_saved
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn lines_of_the_file() {
        let parsed = parse(
            b"7 123\n\n 8\t-5 extra\nabc 4\n9\n10 20\n0 1\n11 1.5\n-12 3\n13  9223372036854775807\n",
        );
        assert_eq!(
            parsed
                .iter()
                .map(|(id, when)| (*id, *when))
                .collect::<Vec<_>>(),
            [(7, 123), (8, -5), (10, 20), (11, 1), (13, i64::MAX)]
        );
        assert_eq!(
            format(&parsed),
            b"7 123\n8 -5\n10 20\n11 1\n13 9223372036854775807\n"
        );
        assert!(parse(b"").is_empty());
    }

    #[test]
    fn kept_between_calls_and_saved() {
        note(0, 5);
        note(-1, 5);
        assert_eq!(last(3), 0);

        let folder = std::env::temp_dir().join(format!("es-viewed-{}", std::process::id()));
        let file = folder.join("viewed.txt");
        let path = file.as_os_str().as_bytes().to_vec();
        load(&path);
        note(3, 100);
        note(5, 200);
        assert_eq!((last(3), last(5)), (100, 200));
        assert!(save());
        assert_eq!(fs::read(&file).unwrap(), b"3 100\n5 200\n");
        assert!(!save());

        let other = folder.join("other.txt");
        let other_path = other.as_os_str().as_bytes().to_vec();
        fs::write(&other, b"9 42\n").unwrap();
        load(&other_path);
        assert_eq!((last(3), last(9)), (0, 42));
        note(9, 43);
        assert!(save());
        assert_eq!(fs::read(&other).unwrap(), b"9 43\n");
        fs::remove_dir_all(&folder).unwrap();
    }
}
