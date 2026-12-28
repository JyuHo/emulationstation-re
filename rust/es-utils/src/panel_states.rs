//! The saved states that the panel shown over a game asks from the emulators that have no command for them.

use crate::path::{combine, stem};
use std::fs::OpenOptions;
use std::io::{self, Read, Seek, SeekFrom, Write};
use std::path::Path;

/// melonDS keeps the state N of a game beside its saves, and loads it with F1 to F8.
pub const MELONDS_SLOTS: i32 = 8;

/// The file of a state of melonDS. `None` if there is no such slot.
pub fn melonds_file(saves: &[u8], system: &[u8], game: &[u8], slot: i32) -> Option<Vec<u8>> {
    if !(1..=MELONDS_SLOTS).contains(&slot) {
        return None;
    }
    let name = [stem(game), format!(".ml{slot}").as_bytes()].concat();
    Some(combine(&combine(saves, system), &name))
}

pub fn free_melonds_slot(used: &[i32]) -> Option<i32> {
    (1..=MELONDS_SLOTS).find(|slot| !used.contains(slot))
}

/// The emulators that save with hotkey + Y: the panel waits for the player to press it.
pub fn saves_with_hotkey(emulator: &[u8]) -> bool {
    let emulators: [&[u8]; 6] = [
        b"libretro",
        b"retroarch",
        b"dolphin",
        b"duckstation",
        b"pcsx2",
        b"ppsspp",
    ];
    emulators.contains(&emulator)
}

/// Where a state of Azahar has its date, in its header.
const AZAHAR_DATE: u64 = 32;
const AZAHAR_HEADER: usize = 40;

/// Azahar can only load its newest state: this one gets the date `now`, in seconds.
pub fn make_newest_of_azahar(file: &Path, now: u64) -> io::Result<()> {
    let mut file = OpenOptions::new().read(true).write(true).open(file)?;
    let mut header = [0; AZAHAR_HEADER];
    file.read_exact(&mut header)?;
    if !header.starts_with(b"CST\x1B") {
        return Err(io::ErrorKind::InvalidData.into());
    }
    file.seek(SeekFrom::Start(AZAHAR_DATE))?;
    file.write_all(&now.to_le_bytes())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn melonds() {
        let file = |slot| melonds_file(b"/saves", b"nds", b"/roms/nds/Game (Europe).nds", slot);
        assert_eq!(file(8).unwrap(), b"/saves/nds/Game (Europe).ml8");
        assert!(file(0).is_none() && file(9).is_none());
        assert_eq!(free_melonds_slot(&[1, 2, 4]), Some(3));
        assert_eq!(free_melonds_slot(&[8, 7, 6, 5, 4, 3, 2, 1]), None);
        assert!(saves_with_hotkey(b"pcsx2") && !saves_with_hotkey(b"melonds"));
    }

    #[test]
    fn azahar() {
        let path = std::env::temp_dir().join(format!("es-azahar-{}", std::process::id()));
        let mut state = b"CST\x1B".to_vec();
        state.resize(300, 7);
        std::fs::write(&path, &state).unwrap();
        make_newest_of_azahar(&path, 0x0102_0304).unwrap();
        state[32..40].copy_from_slice(&[4, 3, 2, 1, 0, 0, 0, 0]);
        assert_eq!(std::fs::read(&path).unwrap(), state);
        for wrong in [&b"CST\x1B"[..], &[0; 300]] {
            std::fs::write(&path, wrong).unwrap();
            assert!(make_newest_of_azahar(&path, 1).is_err());
            assert_eq!(std::fs::read(&path).unwrap(), wrong);
        }
        std::fs::remove_file(path).unwrap();
    }
}
