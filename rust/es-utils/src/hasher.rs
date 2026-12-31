//! Which games the background hasher queues, and the progress that its notification shows.

use crate::case::{lower, make_upper};
use crate::game_hashes::is_known;
use crate::path::extension;

/// HASH_NETPLAY_CRC of ThreadedHasher.
pub const NETPLAY_CRC: u32 = 1;
/// HASH_CHEEVOS_MD5 of ThreadedHasher.
pub const CHEEVOS_MD5: u32 = 2;

/// The work that a game needs: bit 0 for its CRC32, bit 1 for its RetroAchievements hash.
pub fn game_work(
    kind: u32,
    force: bool,
    is_remote: bool,
    crc32: &[u8],
    cheevos_hash: &[u8],
    path: &[u8],
) -> u8 {
    if is_remote {
        return 0;
    }
    let mut work = 0;
    let netplay = kind & NETPLAY_CRC != 0 && (force || crc32.is_empty());
    let mut cheevos = kind & CHEEVOS_MD5 != 0 && (force || !is_known(cheevos_hash));
    if cheevos {
        let extension = lower(extension(path, true));
        // Currently unsupported formats
        if extension == b".pbp" || extension == b".cso" {
            cheevos = false;
        }
    }
    if netplay {
        work |= NETPLAY_CRC as u8;
    }
    if cheevos {
        work |= CHEEVOS_MD5 as u8;
    }
    work
}

/// Whether the hasher looks at a system. `passes_filter`: it is in the list asked for, when there is one.
#[allow(clippy::too_many_arguments)]
pub fn system_selected(
    kind: u32,
    netplay_supported: bool,
    cheevos_supported: bool,
    passes_filter: bool,
    is_group: bool,
    is_collection: bool,
    is_game_system: bool,
    has_root: bool,
    is_group_child: bool,
    is_hidden: bool,
    is_visible: bool,
) -> bool {
    if is_group || is_collection {
        return false;
    }
    let take_netplay = kind & NETPLAY_CRC != 0 && netplay_supported;
    let take_cheevos = kind & CHEEVOS_MD5 != 0 && cheevos_supported;
    if !take_netplay && !take_cheevos {
        return false;
    }
    if !passes_filter || !is_game_system || !has_root {
        return false;
    }
    if is_group_child {
        !is_hidden
    } else {
        is_visible
    }
}

/// The label of the game being hashed.
pub fn format_name(system: &[u8], name: &[u8]) -> Vec<u8> {
    [b"[".as_slice(), system, b"] ", name].concat()
}

/// The percentage of the queue that is done, before the game at the front is taken.
pub fn progress(remaining: usize, total: usize) -> i32 {
    if total == 0 {
        return 0;
    }
    100 - (remaining * 100 / total) as i32
}

/// The hash of a game in upper case, as the RetroAchievements table keys it.
pub fn uppercase_hash(hash: &[u8]) -> Vec<u8> {
    let mut hash = hash.to_vec();
    let length = make_upper(&mut hash);
    hash.truncate(length);
    hash
}

/// The number of threads that hash the games: half of the processors, at least one.
pub fn thread_count(hardware: u32) -> u32 {
    (hardware / 2).max(1)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn games_that_need_a_hash() {
        let unknown = b"";
        let known = b"5d41402abc4b2a76b9719d911017c592";
        let empty_crc = b"";
        let crc = b"12345678";
        assert_eq!(
            game_work(3, false, false, empty_crc, unknown, b"/g/snes/a.sfc"),
            3
        );
        assert_eq!(game_work(3, false, false, crc, known, b"/g/snes/a.sfc"), 0);
        assert_eq!(game_work(3, true, false, crc, known, b"/g/snes/a.sfc"), 3);
        assert_eq!(
            game_work(3, false, true, empty_crc, unknown, b"/g/snes/a.sfc"),
            0
        );
        assert_eq!(
            game_work(1, false, false, empty_crc, unknown, b"/g/psp/a.pbp"),
            1
        );
        assert_eq!(game_work(2, true, false, crc, known, b"/g/psp/a.PBP"), 0);
        assert_eq!(game_work(3, true, false, crc, known, b"/g/psp/a.CSO"), 1);
        assert_eq!(game_work(2, false, false, crc, known, b"/g/snes/a.sfc"), 0);
        assert_eq!(
            game_work(2, false, false, crc, unknown, b"/g/snes/a.sfc"),
            2
        );
    }

    #[test]
    fn systems_that_are_hashed() {
        let selected = |kind,
                        netplay,
                        cheevos,
                        filter,
                        group,
                        collection,
                        game,
                        root,
                        child,
                        hidden,
                        visible| {
            system_selected(
                kind, netplay, cheevos, filter, group, collection, game, root, child, hidden,
                visible,
            )
        };
        assert!(selected(
            3, true, true, true, false, false, true, true, false, false, true
        ));
        assert!(!selected(
            3, false, false, true, false, false, true, true, false, false, true
        ));
        assert!(!selected(
            3, true, true, false, false, false, true, true, false, false, true
        ));
        assert!(!selected(
            3, true, true, true, true, false, true, true, false, false, true
        ));
        assert!(!selected(
            3, true, true, true, false, true, true, true, false, false, true
        ));
        assert!(!selected(
            3, true, true, true, false, false, false, true, false, false, true
        ));
        assert!(!selected(
            3, true, true, true, false, false, true, false, false, false, true
        ));
        assert!(!selected(
            3, true, true, true, false, false, true, true, false, false, false
        ));
        assert!(selected(
            3, true, true, true, false, false, true, true, true, false, false
        ));
        assert!(!selected(
            3, true, true, true, false, false, true, true, true, true, false
        ));
        assert!(!selected(
            1, false, true, true, false, false, true, true, false, false, true
        ));
        assert!(selected(
            1, true, false, true, false, false, true, true, false, false, true
        ));
    }

    #[test]
    fn labels_and_progress() {
        assert_eq!(format_name(b"snes", b"Super Mario"), b"[snes] Super Mario");
        assert_eq!(progress(4, 4), 0);
        assert_eq!(progress(3, 4), 25);
        assert_eq!(progress(1, 3), 67);
        assert_eq!(progress(0, 0), 0);
    }
    #[test]
    fn hashes_and_threads() {
        assert_eq!(uppercase_hash(b"ab12"), b"AB12");
        assert_eq!(uppercase_hash(b""), b"");
        assert_eq!(thread_count(0), 1);
        assert_eq!(thread_count(1), 1);
        assert_eq!(thread_count(4), 2);
        assert_eq!(thread_count(16), 8);
    }
}
