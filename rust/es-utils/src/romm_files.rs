//! What a game of RomM is, from the names of its files. RomM keeps a game as a folder: depending on the system, ES shows
//! it as a playlist, as a folder with an extension, or as one of its files.

use crate::path;
use crate::romm::lower_extension;

/// The files that describe a disc: the raw tracks beside them are not discs on their own.
const SHEETS: [&[u8]; 4] = [b".cue", b".gdi", b".ccd", b".mds"];
const TRACKS: [&[u8]; 9] = [
    b".bin", b".raw", b".img", b".sub", b".mdf", b".wav", b".ogg", b".flac", b".mp3",
];
const PLAYLIST: &[u8] = b".m3u";

/// The systems with games that are folders, and the extensions of these folders.
const FOLDERS: [(&[u8], &[&[u8]]); 7] = [
    (b"dos", &[b".pc", b".dos"]),
    (b"atarist", &[b".gemdos"]),
    (b"ps3", &[b".ps3"]),
    (b"daphne", &[b".daphne"]),
    (b"easyrpg", &[b".easyrpg"]),
    (b"thextech", &[b".smbx"]),
    (b"sonicretro", &[b".son"]),
];

#[derive(Debug, PartialEq, Eq)]
pub enum Game {
    /// Discs, in the order of the playlist.
    Playlist(Vec<usize>),
    /// A folder, and the extension to add to its name.
    Folder(&'static [u8]),
    /// One of the files: the others stay on the server.
    File(usize),
    /// A sheet, with its tracks beside it.
    Sheet(usize),
}

/// What the game is, or nothing if the system cannot show it. The extensions are the ones of the system.
pub fn game(system: &[u8], name: &[u8], extensions: &[&[u8]], files: &[&[u8]]) -> Option<Game> {
    let loads = |extension: &[u8]| extensions.contains(&extension);
    let kinds: Vec<Vec<u8>> = files.iter().map(|file| lower_extension(file)).collect();
    let is_sheet = |kind: &[u8]| SHEETS.contains(&kind);
    let is_track = |kind: &[u8]| TRACKS.contains(&kind);
    if files.is_empty() {
        return None;
    }

    let has_sheet = kinds.iter().any(|kind| is_sheet(kind));
    let is_disc = |kind: &[u8]| kind == PLAYLIST || loads(kind) || has_sheet && is_track(kind);
    if loads(PLAYLIST) && kinds.iter().all(|kind| is_disc(kind)) {
        let discs = playlist(files);
        return (!discs.is_empty()).then_some(Game::Playlist(discs));
    }

    if let Some(extension) = folder_extension(system, name, loads) {
        return Some(Game::Folder(extension));
    }

    let is_base =
        |index: &usize| loads(&kinds[*index]) && title(files[*index]) == Some(Title::Base);
    if let Some(base) = only((0..files.len()).filter(is_base)) {
        return Some(Game::File(base));
    }

    let is_main = |index: &usize| {
        is_sheet(&kinds[*index]) && loads(&kinds[*index]) && !files[*index].contains(&b'/')
    };
    let sheet = only((0..files.len()).filter(is_main))?;
    let has_only_tracks = (0..files.len()).all(|index| index == sheet || is_track(&kinds[index]));
    has_only_tracks.then_some(Game::Sheet(sheet))
}

fn only(mut found: impl Iterator<Item = usize>) -> Option<usize> {
    found.next().filter(|_| found.next().is_none())
}

/// What to add to the name of a game that is a folder: nothing if it already has one of the extensions.
fn folder_extension(
    system: &[u8],
    name: &[u8],
    loads: impl Fn(&[u8]) -> bool,
) -> Option<&'static [u8]> {
    let (_, extensions) = FOLDERS
        .iter()
        .find(|(folder_system, _)| *folder_system == system)?;
    let mut right = extensions
        .iter()
        .copied()
        .filter(|extension| loads(extension));
    let first = right.next()?;
    let current = lower_extension(name);
    let has_one = current == first || right.any(|extension| current == extension);
    Some(if has_one { b"" } else { first })
}

/// The discs of a game: the ones with a number first and in order, then by name.
fn playlist(files: &[&[u8]]) -> Vec<usize> {
    let kinds: Vec<Vec<u8>> = files.iter().map(|file| lower_extension(file)).collect();
    let has_sheet = kinds.iter().any(|kind| SHEETS.contains(&&kind[..]));
    let is_disc = |kind: &[u8]| kind != PLAYLIST && !(has_sheet && TRACKS.contains(&kind));
    let mut discs: Vec<usize> = (0..files.len())
        .filter(|&index| is_disc(&kinds[index]))
        .collect();
    discs.sort_by_key(|&index| {
        let name = path::file_name(files[index]);
        let number = disc_number(name);
        (number.is_none(), number, name)
    });
    discs
}

/// 2 for `(Disc 2)`, `(CD 2)`, `(Disk 2 of 3)`, `(Disc 2A)` and `(Disc B)`.
fn disc_number(name: &[u8]) -> Option<u32> {
    let mut starts = (0..name.len()).filter(|&index| name[index] == b'(');
    starts.find_map(|start| disc_tag(&name[start + 1..]))
}

fn disc_tag(tag: &[u8]) -> Option<u32> {
    let words: [&[u8]; 4] = [b"disc", b"disk", b"cd", b"disque"];
    let is_start = |word: &&&[u8]| {
        tag.get(..word.len())
            .is_some_and(|start| start.eq_ignore_ascii_case(word))
    };
    let tag = &tag[words.iter().find(is_start)?.len()..];

    let (spaces, tag) = split(tag, is_space);
    let (digits, tag) = split(tag, |byte| byte.is_ascii_digit());
    let (letter, tag) = match tag {
        [letter, end @ ..] if letter.is_ascii_alphabetic() => {
            (Some(letter.to_ascii_lowercase()), end)
        }
        _ => (None, tag),
    };
    let number = if digits.is_empty() {
        u32::from(letter.filter(|_| !spaces.is_empty())? - b'a') + 1
    } else {
        digits.iter().fold(0, |value: u32, digit| {
            value
                .saturating_mul(10)
                .saturating_add(u32::from(digit - b'0'))
        })
    };
    is_tag_end(tag).then_some(number)
}

/// Whether this is `)` or ` of 3)`.
fn is_tag_end(tag: &[u8]) -> bool {
    let (spaces, end) = split(tag, is_space);
    let total = end.get(..2).filter(|word| word.eq_ignore_ascii_case(b"of"));
    if spaces.is_empty() || total.is_none() {
        return tag.starts_with(b")");
    }
    let (spaces, end) = split(&end[2..], is_space);
    let (digits, end) = split(end, |byte| byte.is_ascii_digit());
    !spaces.is_empty() && !digits.is_empty() && end.starts_with(b")")
}

fn is_space(byte: &u8) -> bool {
    matches!(byte, b' ' | b'\t'..=b'\r')
}

fn split(text: &[u8], accept: impl Fn(&u8) -> bool) -> (&[u8], &[u8]) {
    let end = text.iter().position(|byte| !accept(byte));
    text.split_at(end.unwrap_or(text.len()))
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Title {
    Base,
    Update,
    Addon,
}

/// What a file of the Switch is, from the id in its name: `[0100FF500E34A000]` is a game, 800 at the end an update.
pub fn title(file: &[u8]) -> Option<Title> {
    let name = path::file_name(file);
    let id = name.windows(18).find(|part| {
        part.starts_with(b"[0100")
            && part[17] == b']'
            && part[5..17].iter().all(u8::is_ascii_hexdigit)
    })?;
    Some(match &id[14..17] {
        b"000" => Title::Base,
        b"800" => Title::Update,
        _ => Title::Addon,
    })
}

/// Whether a path of the server, relative to the folder of the game, stays in it.
pub fn is_safe(path: &[u8]) -> bool {
    let is_relative = !path.is_empty() && !path.starts_with(b"/");
    let is_name = |name: &[u8]| name != b".." && name != b".";
    is_relative
        && !path.contains(&b'\\')
        && !path.contains(&b':')
        && path.split(|&byte| byte == b'/').all(is_name)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn puts_discs_in_order() {
        let files: [&[u8]; 6] = [
            b"G (Disc 10).cue",
            b"G (Disc 2).bin",
            b"G (disk 2 of 9).cue",
            b"a.m3u",
            b"Bonus.cue",
            b"G (CD A).cue",
        ];
        let discs = game(b"psx", b"G", &[b".cue", b".m3u"], &files);
        assert_eq!(discs, Some(Game::Playlist(vec![5, 2, 0, 4])));
        assert_eq!(disc_number(b"G (Discs) (Disc2b)"), Some(2));
        assert_eq!(disc_number(b"G (DiscB) (Disc 2 of)"), None);
    }

    #[test]
    fn knows_folders() {
        let extensions: [&[u8]; 2] = [b".pc", b".zip"];
        assert_eq!(
            game(b"dos", b"Doom", &extensions, &[b"DOOM.EXE"]),
            Some(Game::Folder(b".pc"))
        );
        assert_eq!(
            game(b"dos", b"Doom.PC", &extensions, &[b"DOOM.EXE"]),
            Some(Game::Folder(b""))
        );
        assert_eq!(game(b"snes", b"Doom", &extensions, &[b"DOOM.EXE"]), None);
    }

    #[test]
    fn finds_the_main_file() {
        let files: [&[u8]; 2] = [b"G [0100ff500e34a800].nsp", b"G [0100FF500E34A000].nsp"];
        assert_eq!(
            game(b"switch", b"G", &[b".nsp"], &files),
            Some(Game::File(1))
        );
        let files: [&[u8]; 2] = [b"G.bin", b"G.cue"];
        assert_eq!(
            game(b"saturn", b"G", &[b".cue"], &files),
            Some(Game::Sheet(1))
        );
        assert_eq!(
            game(b"saturn", b"G", &[b".cue"], &[b"G.cue", b"G.txt"]),
            None
        );
    }

    #[test]
    fn stays_in_the_folder() {
        assert!(is_safe(b"disc/a..b.cue"));
        for path in [&b""[..], b"/a", b"a/../b", b"..", b"a\\b", b"c:a", b"./a"] {
            assert!(!is_safe(path));
        }
    }
}
