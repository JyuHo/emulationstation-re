//! The folder of the games. The files of ES write it `~/ROMs`, or `./ROMs` in the collections, even when the player chose
//! another one: they stay right when the choice changes.

use crate::path::{generic, normalize};

/// Where the games are
#[derive(Clone, Copy)]
pub struct Places<'a> {
    pub home: &'a [u8],
    /// The folder that the player chose in the place of `ROMs`, or an empty text
    pub chosen: &'a [u8],
    /// The usual folder of the games (`home/ROMs`, or `home/library/roms` on Windows portable)
    pub usual: &'a [u8],
}

/// What follows the folder: empty for the folder itself, else it starts with `/`
fn inside<'a>(path: &'a [u8], folder: &[u8]) -> Option<&'a [u8]> {
    let rest = path.strip_prefix(folder)?;
    (rest.is_empty() || rest.starts_with(b"/")).then_some(rest)
}

impl Places<'_> {
    /// Whether this is the chosen folder, or what is in it
    pub fn is_chosen(&self, path: &[u8]) -> bool {
        !self.chosen.is_empty() && inside(path, self.chosen).is_some()
    }

    /// The path of a folder of `es_systems.cfg`
    pub fn folder(&self, written: &[u8]) -> Vec<u8> {
        let path = generic(written);
        let Some(rest) = path.strip_prefix(b"~") else {
            return path.into_owned();
        };
        let whole =
            |start: &[u8], rest: &[u8]| normalize(&generic(&[start, rest].concat())).into_owned();
        match inside(rest, b"/ROMs") {
            Some(games) if !self.chosen.is_empty() => whole(self.chosen, games),
            Some(games) if !self.usual.is_empty() => whole(self.usual, games),
            _ => whole(self.home, rest),
        }
    }

    /// The path of a game of a collection, if it is in the chosen or in the usual folder
    pub fn game(&self, written: &[u8]) -> Option<Vec<u8>> {
        let rest = written.strip_prefix(b"~").or(written.strip_prefix(b"."))?;
        let game = inside(rest, b"/ROMs")?;
        let folder = if self.chosen.is_empty() {
            self.usual
        } else {
            self.chosen
        };
        (!folder.is_empty()).then(|| [folder, game].concat())
    }

    /// What a collection writes for a game, if the choice of the folder changes it
    pub fn written(&self, game: &[u8]) -> Option<Vec<u8>> {
        if self.chosen.is_empty() {
            return None;
        }
        if let Some(rest) = inside(game, self.chosen) {
            return Some([b"./ROMs", rest].concat());
        }
        // `./ROMs` would be the chosen one
        let own = [self.home, b"/ROMs"].concat();
        inside(game, &own).map(|_| game.to_vec())
    }
}

/// Adds to the new content of a collection the games of the old one that were not found: their disk can be absent.
/// `is_lost`: whether a game, as it is written, was not found.
pub fn keep_lost(old: &[u8], new: &[u8], is_lost: impl Fn(&[u8]) -> bool) -> Vec<u8> {
    let mut content = new.to_vec();
    for game in crate::collections::games(old) {
        let is_there = crate::collections::games(new).any(|other| other == game);
        if !is_there && is_lost(game) {
            content.extend_from_slice(game);
            content.push(b'\n');
        }
    }
    content
}

#[cfg(test)]
mod tests {
    use super::*;

    const DEFAULT: Places = Places {
        home: b"/home/me",
        chosen: b"",
        usual: b"/home/me/ROMs",
    };
    const CHOSEN: Places = Places {
        home: b"/home/me",
        chosen: b"/disk/games",
        usual: b"/home/me/ROMs",
    };
    const PORTABLE: Places = Places {
        home: b"/app",
        chosen: b"",
        usual: b"/app/library/roms",
    };

    #[test]
    fn folders() {
        for (written, default, chosen) in [
            ("~/ROMs//nes/", "/home/me/ROMs/nes", "/disk/games/nes"),
            ("~\\ROMs\\nes", "/home/me/ROMs/nes", "/disk/games/nes"),
            ("~/ROMs", "/home/me/ROMs", "/disk/games"),
            ("~/ROMs2/nes", "/home/me/ROMs2/nes", "/home/me/ROMs2/nes"),
            ("~/a/../b", "/home/me/b", "/home/me/b"),
            ("/a/../b", "/a/../b", "/a/../b"),
            ("", "", ""),
        ] {
            assert_eq!(DEFAULT.folder(written.as_bytes()), default.as_bytes());
            assert_eq!(CHOSEN.folder(written.as_bytes()), chosen.as_bytes());
        }
        assert_eq!(PORTABLE.folder(b"~/ROMs/nes"), b"/app/library/roms/nes");
        assert_eq!(PORTABLE.folder(b"~/ROMs2/nes"), b"/app/ROMs2/nes");
        assert!(CHOSEN.is_chosen(b"/disk/games/nes") && !CHOSEN.is_chosen(b"/disk/games2"));
        assert!(!DEFAULT.is_chosen(b"/home/me/ROMs/nes"));
    }

    #[test]
    fn games_of_collections() {
        let game = b"/disk/games/nes/a.nes";
        assert_eq!(CHOSEN.written(game).unwrap(), b"./ROMs/nes/a.nes");
        assert_eq!(CHOSEN.written(b"/disk/other/a.nes"), None);
        let own = b"/home/me/ROMs/nes/a.nes";
        assert_eq!(CHOSEN.written(own).unwrap(), own);
        for written in ["./ROMs/nes/a.nes", "~/ROMs/nes/a.nes"] {
            assert_eq!(CHOSEN.game(written.as_bytes()).unwrap(), game);
            assert_eq!(
                DEFAULT.game(written.as_bytes()).unwrap(),
                b"/home/me/ROMs/nes/a.nes"
            );
            assert_eq!(
                PORTABLE.game(written.as_bytes()).unwrap(),
                b"/app/library/roms/nes/a.nes"
            );
        }
        assert_eq!(CHOSEN.game(b"/ROMs/nes/a.nes"), None);
        assert_eq!(CHOSEN.game(b"./other/a.nes"), None);
        assert_eq!(DEFAULT.written(game), None);
    }

    #[test]
    fn lost_games() {
        let old = b"./ROMs/a\n./ROMs/b\n/c\n";
        let kept = keep_lost(old, b"./ROMs/a\n/new\n", |game| game != b"/c");
        assert_eq!(kept, b"./ROMs/a\n/new\n./ROMs/b\n");
    }
}
