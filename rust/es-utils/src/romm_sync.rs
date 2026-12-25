//! The synchronization of the saves with `RomM`: what ES tells the server about the saves that it has, and what to do of
//! each answer.

use crate::romm::escape;
use std::collections::BTreeSet;

/// A save or a saved state on this device
#[derive(Clone, Copy, Debug)]
pub struct Local<'a> {
    pub game: i32,
    pub file_name: &'a [u8],
    pub slot: &'a [u8],
    pub emulator: &'a [u8],
    pub hash: &'a [u8],
    pub updated_at: &'a [u8],
    pub size: i64,
}

fn quoted(text: &[u8], out: &mut Vec<u8>) {
    out.push(b'"');
    escape(text, |piece| out.extend(piece));
    out.push(b'"');
}

/// Writes the items with commas between them.
fn list<T>(items: impl IntoIterator<Item = T>, out: &mut Vec<u8>, write: fn(T, &mut Vec<u8>)) {
    for (index, item) in items.into_iter().enumerate() {
        if index > 0 {
            out.push(b',');
        }
        write(item, out);
    }
}

fn local(save: &Local, out: &mut Vec<u8>) {
    out.extend(format!(r#"{{"rom_id":{}"#, save.game).as_bytes());
    let texts = [
        ("file_name", save.file_name),
        ("slot", save.slot),
        ("emulator", save.emulator),
        ("content_hash", save.hash),
        ("updated_at", save.updated_at),
    ];
    for (name, text) in texts {
        out.extend(format!(r#","{name}":"#).as_bytes());
        quoted(text, out);
    }
    out.extend(format!(r#","file_size_bytes":{}}}"#, save.size).as_bytes());
}

/// The request that asks the server what to do. `games` and `emulators` are what is synchronized, even without a save on
/// this device; the same ones can be there several times.
pub fn request(device: &[u8], saves: &[Local], games: &[i32], emulators: &[&[u8]]) -> Vec<u8> {
    let mut out = br#"{"device_id":"#.to_vec();
    if device.is_empty() {
        out.extend(b"null");
    } else {
        quoted(device, &mut out);
    }
    out.extend(br#","saves":["#);
    list(saves, &mut out, local);
    out.extend(br#"],"rom_ids":["#);
    let games: BTreeSet<_> = games.iter().collect();
    list(games, &mut out, |game, out| {
        out.extend(game.to_string().as_bytes());
    });
    out.extend(br#"],"emulators":["#);
    let emulators: BTreeSet<_> = emulators.iter().collect();
    list(emulators, &mut out, |emulator, out| quoted(emulator, out));
    out.extend(br#"],"restore_unlisted":true}"#);
    out
}

/// What to do when a save changed on both sides
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Policy {
    /// The user will choose
    Skip,
    KeepLocal,
    UseServer,
}

/// What to do of an answer of the server
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Step {
    Nothing,
    /// A save without slot is an archive, that stays on the server
    Archive,
    /// The user must choose
    Conflict,
    /// The emulator has no place for it
    NoPlace,
    Upload,
    /// The server wants a save that is not there
    NothingToUpload,
    Download,
    Delete,
    Unknown,
}

/// `is_here`: whether this device has a save in the slot. `has_place`: whether the emulator can have one.
pub fn step(action: &[u8], slot: &[u8], policy: Policy, is_here: bool, has_place: bool) -> Step {
    let step = match action {
        b"no_op" => return Step::Nothing,
        _ if slot.is_empty() => return Step::Archive,
        b"conflict" => match policy {
            Policy::Skip => return Step::Conflict,
            Policy::KeepLocal if is_here => Step::Upload,
            Policy::KeepLocal | Policy::UseServer => Step::Download,
        },
        b"upload" => Step::Upload,
        b"download" => Step::Download,
        b"delete" => Step::Delete,
        _ => Step::Unknown,
    };
    match step {
        Step::Upload if !is_here => Step::NothingToUpload,
        Step::Download | Step::Delete if !has_place => Step::NoPlace,
        step => step,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn requests() {
        let save = Local {
            game: 7,
            file_name: b"Mario \"3\".srm",
            slot: b"battery",
            emulator: b"snes9x",
            hash: b"abc",
            updated_at: b"2026-12-25T03:00:00Z",
            size: 8192,
        };
        let text = request(b"pc", &[save, save], &[9, 7, 9], &[b"snes9x", b"a", b"a"]);
        let one = r#"{"rom_id":7,"file_name":"Mario \"3\".srm","slot":"battery","emulator":"snes9x","content_hash":"abc","updated_at":"2026-12-25T03:00:00Z","file_size_bytes":8192}"#;
        let expected = format!(
            r#"{{"device_id":"pc","saves":[{one},{one}],"rom_ids":[7,9],"emulators":["a","snes9x"],"restore_unlisted":true}}"#
        );
        assert_eq!(String::from_utf8(text).unwrap(), expected);
        let empty =
            r#"{"device_id":null,"saves":[],"rom_ids":[],"emulators":[],"restore_unlisted":true}"#;
        assert_eq!(request(b"", &[], &[], &[]), empty.as_bytes());
    }

    #[test]
    fn steps() {
        let all =
            |action: &str, policy, is_here| step(action.as_bytes(), b"s", policy, is_here, true);
        assert_eq!(all("no_op", Policy::Skip, true), Step::Nothing);
        assert_eq!(all("upload", Policy::Skip, true), Step::Upload);
        assert_eq!(all("upload", Policy::Skip, false), Step::NothingToUpload);
        assert_eq!(all("delete", Policy::Skip, true), Step::Delete);
        assert_eq!(all("other", Policy::Skip, true), Step::Unknown);
        assert_eq!(all("conflict", Policy::Skip, true), Step::Conflict);
        assert_eq!(all("conflict", Policy::KeepLocal, true), Step::Upload);
        // Nothing to keep
        assert_eq!(all("conflict", Policy::KeepLocal, false), Step::Download);
        assert_eq!(all("conflict", Policy::UseServer, true), Step::Download);
        assert_eq!(
            step(b"delete", b"", Policy::Skip, true, true),
            Step::Archive
        );
        for action in ["download", "delete"] {
            let step = step(action.as_bytes(), b"s", Policy::Skip, true, false);
            assert_eq!(step, Step::NoPlace);
        }
    }
}
