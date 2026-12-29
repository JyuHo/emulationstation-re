//! The CRC32 and the MD5 that tell which game a file is, for NetPlay, RetroAchievements and the scrapers. For some
//! systems, they are those of the game in the archive and not of the archive.

use crate::disk::to_path;
use crate::files::crc32_of_file;
use crate::md5::Md5;
use crate::path::extension;
use crate::program;
use crate::zip::{Archive, Entry};
use std::ffi::OsStr;
use std::path::Path;

/// The MD5 of an empty file. ES wrote it for the `.7z` archives that it could not read.
const EMPTY_MD5: &[u8] = b"d41d8cd98f00b204e9800998ecf8427e";

/// The program of 7-Zip: the first one that is installed.
pub fn seven_zip() -> &'static str {
    ["7zr", "7z", "7za"]
        .into_iter()
        .find(|name| program::find(Path::new(name)).is_some())
        .unwrap_or("7zr")
}

/// Whether a hash of the list of games can be kept.
pub fn is_known(md5: &[u8]) -> bool {
    !md5.is_empty() && !md5.eq_ignore_ascii_case(EMPTY_MD5)
}

fn has_extension(path: &[u8], wanted: &[u8]) -> bool {
    extension(path, true).eq_ignore_ascii_case(wanted)
}

/// The only file of an archive, besides its texts.
fn only_file(archive: &Archive) -> Option<&Entry> {
    let mut files = archive.entries().iter().filter(|entry| {
        let name = &entry.name[..];
        !name.is_empty() && !name.ends_with(b"/") && extension(name, true) != b".txt"
    });
    let file = files.next()?;
    files.next().is_none().then_some(file)
}

/// The MD5 of what a `.7z` archive holds, if it can be read to its end.
fn seven_zip_md5(archive: &Path) -> Option<String> {
    let arguments = [OsStr::new("x"), OsStr::new("-so"), archive.as_os_str()];
    let (mut md5, mut is_empty) = (Md5::new(), true);
    let code = program::read(Path::new(seven_zip()), &arguments, |piece| {
        md5.update(piece);
        is_empty = false;
    });
    (code == Some(0) && !is_empty).then(|| crate::hex(&md5.digest()))
}

/// The CRC of the first file in what `7z l -slt` prints. The line of a folder or of an empty file has no value.
fn first_crc(list: &[u8]) -> Option<String> {
    list.split(|&byte| byte == b'\n')
        .filter_map(|line| line.strip_prefix(b"CRC = ")?.get(..8))
        .find_map(|crc| String::from_utf8(crc.to_vec()).ok())
}

fn seven_zip_crc32(archive: &Path) -> Option<String> {
    let arguments = [OsStr::new("l"), OsStr::new("-slt"), archive.as_os_str()];
    let mut list = Vec::new();
    let code = program::read(Path::new(seven_zip()), &arguments, |piece| {
        list.extend(piece)
    });
    (code == Some(0)).then(|| first_crc(&list))?
}

/// The CRC32 of a game. That of a file is the one of its first 64 MB.
pub fn crc32(game: &[u8], in_archive: bool) -> Option<String> {
    let path = to_path(game);
    if in_archive && has_extension(game, b".7z") {
        if let Some(crc) = seven_zip_crc32(path) {
            return Some(crc);
        }
    } else if in_archive && has_extension(game, b".zip") {
        let archive = Archive::open(path).ok();
        if let Some(file) = archive.as_ref().and_then(only_file) {
            return Some(format!("{:08X}", file.crc));
        }
    }
    crc32_of_file(path).ok().map(|crc| format!("{crc:08X}"))
}

/// The MD5 of a game, or nothing if it cannot be read.
pub fn md5(game: &[u8], in_archive: bool) -> Option<String> {
    let path = to_path(game);
    if in_archive && has_extension(game, b".7z") {
        if let Some(md5) = seven_zip_md5(path) {
            return Some(md5);
        }
    } else if in_archive && has_extension(game, b".zip") {
        let archive = Archive::open(path).ok();
        if let Some((archive, file)) = archive
            .as_ref()
            .and_then(|archive| Some((archive, only_file(archive)?)))
        {
            let mut md5 = Md5::new();
            let result = archive.read(file, |_, piece| {
                md5.update(piece);
                Ok(())
            });
            return result.is_ok().then(|| crate::hex(&md5.digest()));
        }
    }
    let mut md5 = Md5::new();
    crate::blocks::read_file(path, |piece| md5.update(piece)).ok()?;
    Some(crate::hex(&md5.digest()))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn list_of_seven_zip() {
        let list =
            b"Path = CRC = 1\n\nPath = a\nCRC = \n\nPath = b\nCRC = 3610A686\r\n\nCRC = 6C09FF9D\n";
        assert_eq!(first_crc(list).as_deref(), Some("3610A686"));
        assert_eq!(first_crc(b"CRC = \nCRC = 12"), None);
    }

    #[test]
    fn known() {
        assert!(is_known(b"5d41402abc4b2a76b9719d911017c592"));
        assert!(!is_known(b"") && !is_known(&EMPTY_MD5.to_ascii_uppercase()));
    }

    #[test]
    fn missing_files() {
        for game in [&b"/no/game.zip"[..], b"/no/game.7z", b"/no/game.sfc"] {
            assert_eq!((crc32(game, true), md5(game, true)), (None, None));
        }
    }
}
