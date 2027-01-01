//! Finds the games of the NetPlay lobby on this computer.

use crate::case::lower;
use crate::netplay_lobby::Found;
use crate::text::{remove_parenthesis, replace};

/// The names of the cores in the lobby that are not the ones of their files.
const CORES: [(&str, &str); 23] = [
    ("Beetle NeoPop", "mednafen_ngp"),
    ("Beetle PCE Fast", "pce"),
    ("Beetle SuperGrafx", "mednafen_supergrafx"),
    ("Beetle VB", "vb"),
    ("Beetle WonderSwan", "mednafen_wswan"),
    ("DOSBox-SVN", "dosbox"),
    ("EightyOne", "81"),
    ("FB Alpha 2012 Neo Geo", "fbalpha2012_neogeo"),
    ("FB Alpha 2012", "fbalpha2012"),
    ("FB Alpha", "fbalpha"),
    ("FinalBurn Neo", "fbneo"),
    ("Game & Watch", "gw"),
    ("Genesis Plus GX", "genesisplusgx"),
    ("MAME 2000", "imame4all"),
    ("MAME 2003 (0.78)", "mame2003"),
    ("MAME 2003-Plus", "mame078plus"),
    ("MAME 2010", "mame0139"),
    ("MAME 2014", "mame2014"),
    ("PCSX-ReARMed", "pcsx_rearmed"),
    ("Snes9x 2002", "pocketsnes"),
    ("Snes9x 2010", "snes9x_next"),
    ("TGB Dual", "tgbdual"),
    ("VICE x64", "vice"),
];

fn replaced(text: &[u8], what: &[u8], with: &[u8]) -> Vec<u8> {
    let mut result = Vec::with_capacity(text.len());
    replace(text, what, with, |piece| result.extend(piece));
    result
}

/// The core that has this name in the lobby.
pub fn core(name: &[u8]) -> Vec<u8> {
    match CORES.iter().find(|(lobby, _)| lobby.as_bytes() == name) {
        Some((_, core)) => (*core).into(),
        None => lower(&replaced(name, b" ", b"_")),
    }
}

/// The name of a game without what changes from one computer to another.
pub fn game_name(name: &[u8]) -> Vec<u8> {
    let name = replaced(&lower(name), b"_", b" ");
    remove_parenthesis(&replaced(&replaced(&name, b".", b""), b"'", b""))
}

/// Whether it is the game of the lobby. `wanted` comes from `game_name`, `file` is the name of the file, without its extension.
pub fn is_game(name: &[u8], file: &[u8], wanted: &[u8]) -> bool {
    let name = game_name(name);
    let without_space = |text: &[u8]| replaced(text, b" ", b"");
    name == wanted || game_name(file) == wanted || without_space(&name) == without_space(wanted)
}

/// Whether a system has the core of a game: the known names are compared without case.
pub fn has_core(core: &[u8], known_names: &[&[u8]]) -> bool {
    known_names
        .iter()
        .any(|known| lower(known).as_slice() == core)
}

/// Whether a system can be searched for a game of the lobby: its emulator supports NetPlay,
/// and, when looking for it by name, its cores have the one of the game.
pub fn searchable_system(is_netplay_supported: bool, requires_core: bool, has_core: bool) -> bool {
    is_netplay_supported && (!requires_core || has_core)
}

/// What this computer has for a game of the lobby.
pub fn found(
    is_lan: bool,
    has_file: bool,
    crc: &[u8],
    file_crc: &[u8],
    lobby_core: &[u8],
    file_has_core: bool,
) -> Found {
    Found {
        is_lan,
        is_here: has_file,
        is_same_file: has_file && !crc.is_empty() && file_crc == crc,
        has_core: has_file && !lobby_core.is_empty() && file_has_core,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cores() {
        assert_eq!(
            (core(b"Snes9x 2010"), core(b"Mupen64Plus Next")),
            (b"snes9x_next".to_vec(), b"mupen64plus_next".to_vec())
        );
    }

    #[test]
    fn a_core_has_a_name_without_case() {
        let names: [&[u8]; 2] = [b"Snes9x 2010", b"Genesis Plus GX"];
        assert!(has_core(b"genesis plus gx", &names));
        assert!(has_core(b"snes9x 2010", &names));
        assert!(!has_core(b"snes9x", &names));
        assert!(!has_core(b"", &names));
        assert!(!has_core(b"", &[]));
    }

    #[test]
    fn the_systems_searched_for_netplay() {
        assert!(searchable_system(true, false, false));
        assert!(!searchable_system(false, false, true));
        assert!(searchable_system(true, true, true));
        assert!(!searchable_system(true, true, false));
    }

    #[test]
    fn what_this_computer_has_of_a_game() {
        assert_eq!(
            found(false, false, b"AB", b"AB", b"Snes9x", true),
            Found {
                is_lan: false,
                is_here: false,
                is_same_file: false,
                has_core: false
            }
        );
        assert_eq!(
            found(true, true, b"AB", b"AB", b"Snes9x", true),
            Found {
                is_lan: true,
                is_here: true,
                is_same_file: true,
                has_core: true
            }
        );
        assert_eq!(
            found(false, true, b"", b"AB", b"", true),
            Found {
                is_lan: false,
                is_here: true,
                is_same_file: false,
                has_core: false
            }
        );
        let other = found(false, true, b"AB", b"CD", b"Snes9x", false);
        assert!(other.is_here && !other.is_same_file && !other.has_core);
    }

    #[test]
    fn games() {
        let wanted = game_name(b"Dr. Mario's_Game (USA)");
        assert_eq!(wanted, b"dr marios game");
        assert!(is_game(b"DR MARIOS GAME (Europe)", b"other", &wanted));
        assert!(is_game(b"other", b"Dr. Marios Game", &wanted));
        assert!(is_game(b"DrMarios Game", b"other", &wanted));
        assert!(!is_game(b"other", b"DrMarios Game", &wanted));
    }
}
