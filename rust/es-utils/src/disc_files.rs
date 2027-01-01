//! The files that come with a game on discs, named by its `.cue`, `.gdi`, `.ccd` or `.m3u`.

use crate::disk::{self, Cache};
use crate::json::{Json, Value};
use crate::json_write::Writer;
use crate::{case, files, path, text};
use std::collections::BTreeSet;

/// The kinds of files that name others, in small letters.
pub fn names_files(extension: &[u8]) -> bool {
    matches!(extension, b".m3u" | b".cue" | b".ccd" | b".gdi")
}

/// Whether a game has files of its own that its file names: only its own path, an extension that names files (
/// `.cue`, `.m3u`, `.ccd`, `.gdi`), a system that accepts that extension, and several extensions on the system.
pub fn has_content_files(path: &[u8], is_source: bool, extensions: &[&[u8]]) -> bool {
    if path.is_empty() || !is_source {
        return false;
    }
    let extension = case::lower(path::extension(path, true));
    names_files(&extension)
        && extensions
            .iter()
            .any(|other| *other == extension.as_slice())
        && extensions.len() > 1
}

/// Gives the names of the files, as they are written next to `game`. `contents`: what is in this file.
fn read(game: &[u8], contents: &[u8], mut found: impl FnMut(&[u8])) {
    let extension = path::extension(game, true).to_ascii_lowercase();
    let lines = contents.split(|byte| *byte == b'\n');
    match extension.as_slice() {
        b".cue" => {
            for line in lines.filter(|line| line.starts_with(b"FILE")) {
                if let Some(name) = words(line).get(1) {
                    found(name);
                }
            }
        }
        // The number, the start, the type, the size of a sector, the name and the offset of a track
        b".gdi" => {
            for words in lines.map(words).filter(|words| words.len() > 5) {
                if words[4].contains(&b'.') {
                    found(words[4]);
                }
            }
        }
        b".ccd" => {
            for extension in [&b".cue"[..], b".img", b".bin", b".sub"] {
                found(&[path::stem(game), extension].concat());
            }
        }
        b".m3u" => {
            for line in lines.map(text::trim) {
                if !line.is_empty() && line[0] != b'#' {
                    let name: Vec<u8> = line
                        .iter()
                        .map(|byte| if *byte == b'\\' { b'/' } else { *byte })
                        .collect();
                    found(&name);
                }
            }
        }
        _ => {}
    }
}

/// The whole paths of the files that a game names. `contents`: what is in its file
pub fn paths(game: &[u8], contents: &[u8]) -> BTreeSet<Vec<u8>> {
    let folder = [path::parent(game), b"/"].concat();
    let is_playlist = path::extension(game, true).eq_ignore_ascii_case(b".m3u");
    let mut found = BTreeSet::new();
    read(game, contents, |name| {
        let inside = || [&folder, name].concat();
        found.insert(if !is_playlist {
            inside()
        } else if path::is_absolute(name) {
            path::generic(name).into_owned()
        } else {
            path::normalize(&path::generic(&inside())).into_owned()
        });
    });
    found
}

/// The files of a game on discs, that the lists do not show
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Discs {
    pub files: Vec<Vec<u8>>,
    /// What to remember of them, if they were read again
    pub memory: Option<Vec<u8>>,
}

/// What was remembered, if the file of the game did not change since
fn remembered(memory: &[u8], stamp: &[u8], root: &[u8]) -> Option<Vec<Vec<u8>>> {
    let json = Json::parse(memory).ok()?;
    if !matches!(json.value(0), Value::Array(_)) {
        return None;
    }
    let texts = json.children(0).iter().map(|node| match json.value(*node) {
        Value::Text(text) => Some(text.as_slice()),
        _ => None,
    });
    let mut texts = texts.peekable();
    if *texts.peek()? != Some(stamp) {
        return None;
    }
    let files = texts.flatten();
    let files = files.filter(|file| !file.starts_with(b"mtime:") && !file.ends_with(b"/"));
    let whole = files.map(|file| {
        if path::is_absolute(file) {
            return path::generic(file).into_owned();
        }
        let file = [root, b"/", file].concat();
        path::normalize(&path::generic(&file)).into_owned()
    });
    Some(whole.collect())
}

/// Finds the files of a game: in what was remembered, or in its own file. A folder has all that is in it.
/// `root`: the folder of the system, `home`: the one of the user
pub fn look(game: &[u8], root: &[u8], home: &[u8], memory: &[u8], cache: Option<&Cache>) -> Discs {
    let info = files::info(disk::to_path(&path::generic(game)));
    let stamp = format!("mtime:{}", info.map_or(0, |info| info.modified)).into_bytes();
    if let Some(files) = remembered(memory, &stamp, root) {
        return Discs {
            files,
            memory: None,
        };
    }

    let is_folder = cache
        .map_or_else(|| disk::state(game), |cache| cache.state(game))
        .is_folder;
    let files = if is_folder {
        let mut files = BTreeSet::new();
        disk::walk(game, true, cache, &mut |item| {
            files.insert(item.path.clone());
        });
        files
    } else {
        paths(game, &files::read_text(disk::to_path(game)))
    };

    let mut json = Writer::new(None);
    json.open(b'[');
    json.text(&stamp);
    for file in &files {
        json.text(&path::create_relative(file, root, home));
    }
    json.close(b']');
    Discs {
        files: files.into_iter().collect(),
        memory: Some(json.as_text().into()),
    }
}

/// The words of a line. Quotes keep the spaces of a name.
fn words(line: &[u8]) -> Vec<&[u8]> {
    let line = text::until_zero(line);
    let mut words = Vec::new();
    let mut start = 0;
    let mut is_quoted = false;
    for end in 0..=line.len() {
        let byte = line.get(end).copied();
        if byte == Some(b'"') {
            is_quoted = !is_quoted;
            if is_quoted {
                start = end + 1;
            }
        }
        if !is_quoted && matches!(byte, None | Some(b'"' | b' ' | b'\t' | b'\r')) {
            if start < end {
                words.push(&line[start..end]);
            }
            start = end + 1;
        }
    }
    words
}

#[cfg(test)]
mod tests {
    use super::*;

    fn files(game: &str, contents: &str) -> Vec<String> {
        let mut files = Vec::new();
        read(game.as_bytes(), contents.as_bytes(), |name| {
            files.push(String::from_utf8_lossy(name).into_owned());
        });
        files
    }

    #[test]
    fn sheets() {
        let cue =
            "FILE \"Game (Track 1).bin\" BINARY\r\n  TRACK 01 MODE1/2352\r\nFILE two.bin BINARY";
        assert_eq!(
            files("/roms/Game.CUE", cue),
            ["Game (Track 1).bin", "two.bin"]
        );
        assert_eq!(
            files("/roms/Game.cue", "FILE\nFILE \"never closed BINARY"),
            [""; 0]
        );

        let gdi = "3\n1 0 4 2352 track01.bin 0\n2 600 0 2352 \"track 02.raw\" 0\n3 1 4 2352 none 0\n1 0 4 2352 a.bin";
        assert_eq!(
            files("/roms/Game.gdi", gdi),
            ["track01.bin", "track 02.raw"]
        );
        assert_eq!(
            files("/roms/My.Game.ccd", "")[..2],
            ["My.Game.cue", "My.Game.img"]
        );
    }

    #[test]
    fn playlist() {
        let list = "#EXTM3U\r\n Game (Disc 1).cue \r\n\r\ndiscs\\2.chd\n/other/3.chd";
        let discs = ["Game (Disc 1).cue", "discs/2.chd", "/other/3.chd"];
        assert_eq!(files("/roms/Game.m3u", list), discs);
        assert_eq!(files("/roms/Game.iso", list), [""; 0]);
        assert!(names_files(b".m3u") && !names_files(b".iso"));
    }

    #[test]
    fn memory() {
        let root = std::env::temp_dir().join(format!("es-discs-{}", std::process::id()));
        std::fs::create_dir_all(root.join("discs")).unwrap();
        let game = root.join("Game.m3u");
        std::fs::write(&game, "discs/2.chd\ndiscs/../1.chd\n/zzz/3.chd\n").unwrap();
        let [root_path, game] = [&root, &game].map(|path| crate::os::path_bytes(path).into_owned());
        let look = |memory: &[u8]| look(&game, &root_path, b"", memory, None);

        let first = look(b"");
        // the order follows the whole paths, that do not start in the same way on every computer
        let mut names: Vec<_> = first
            .files
            .iter()
            .map(|file| path::file_name(file))
            .collect();
        names.sort_unstable();
        assert_eq!(names, [b"1.chd", b"2.chd", b"3.chd"]);
        let memory = first.memory.unwrap();
        assert!(memory.starts_with(b"[\"mtime:"));
        for file in ["\"./1.chd\"", "\"./discs/2.chd\"", "\"/zzz/3.chd\""] {
            let mut parts = memory.windows(file.len());
            assert!(parts.any(|part| part == file.as_bytes()), "{file}");
        }

        let again = look(&memory);
        assert_eq!((again.files, again.memory), (first.files.clone(), None));
        for old in [
            &br#"["mtime:1","./a.chd"]"#[..],
            b"{}",
            b"[]",
            b"[1]",
            b"broken",
        ] {
            assert_eq!(look(old).files, first.files);
        }
        std::fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn games_with_content_files() {
        assert!(!has_content_files(b"", true, &[b".cue", b".bin"]));
        assert!(!has_content_files(b"/r/g.cue", false, &[b".cue", b".bin"]));
        assert!(!has_content_files(b"/r/g.cue", true, &[b".cue"]));
        assert!(!has_content_files(b"/r/g.cue", true, &[b".bin", b".iso"]));
        assert!(has_content_files(b"/r/g.CUE", true, &[b".cue", b".bin"]));
        assert!(has_content_files(b"/r/g.m3u", true, &[b".m3u", b".bin"]));
        assert!(has_content_files(b"/r/g.gdi", true, &[b".gdi", b".bin"]));
        assert!(has_content_files(b"/r/g.ccd", true, &[b".ccd", b".cue"]));
        assert!(!has_content_files(b"/r/g.iso", true, &[b".iso", b".cue"]));
        // the extension is read from the whole path, as Utils::FileSystem::getExtension
        assert!(has_content_files(
            b"/r/dir.with.dot/g.CUE",
            true,
            &[b".cue", b".bin"]
        ));
        assert!(!has_content_files(b"/r/.cue/g", true, &[b".cue", b".bin"]));
    }
}
