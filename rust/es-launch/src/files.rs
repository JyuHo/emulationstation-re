// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! The files around a game, for all the emulators.

use crate::launch::{bytes, path};
use es_utils::os;
use es_utils::replace::{replace, Kind};
use std::path::{Path, PathBuf};
use std::{fs, io};

/// `join`, with the "/" of ES on all the systems: in the settings of some emulators, the "\" of Windows is something else
pub trait At {
    fn at(&self, name: impl AsRef<Path>) -> PathBuf;
}

impl At for Path {
    fn at(&self, name: impl AsRef<Path>) -> PathBuf {
        let (folder, name) = (bytes(self), name.as_ref());
        if folder.is_empty() || name.is_absolute() {
            return name.into();
        }
        let between: &[u8] = if folder.ends_with(b"/") { b"" } else { b"/" };
        path(&[folder, between, bytes(name)].concat()).into()
    }
}

/// ES writes "/", but a path can come from Windows
fn is_separator(byte: u8) -> bool {
    byte == b'/' || (cfg!(windows) && byte == b'\\')
}

/// The folder of a path, as `parent_path` of C++: what is before the last "/". That of "/roms/a/" is "/roms/a".
pub fn parent(file: &Path) -> &Path {
    let text = bytes(file);
    let Some(end) = text.iter().rposition(|c| is_separator(*c)) else {
        return Path::new("");
    };
    let end = text[..end].iter().rposition(|c| !is_separator(*c));
    let length = end.map_or(1, |end| end + 1);
    // "C:" alone is another folder than "C:/"
    let is_disk = cfg!(windows) && text[..length].ends_with(b":");
    path(&text[..length + usize::from(is_disk)])
}

/// What is after the last "/", as `filename` of C++
pub fn name(file: &Path) -> &[u8] {
    let mut names = bytes(file).rsplit(|c| is_separator(*c));
    names.next().unwrap_or_default()
}

/// The name of a file and its extension, with its dot, as `stem` and `extension` of C++. A path that ends with "/" has
/// no name, and that of a hidden file is not an extension.
pub fn split_name(file: &Path) -> (&[u8], &[u8]) {
    let name = name(file);
    match name.iter().rposition(|c| *c == b'.') {
        Some(dot) if dot > 0 && name != b".." => name.split_at(dot),
        _ => (name, b""),
    }
}

/// The folder of a game, that is a file or the folder itself
pub fn game_folder(rom: &Path) -> &Path {
    if rom.is_dir() {
        rom
    } else {
        parent(rom)
    }
}

/// What is in a folder, in the order of the disk. Nothing when it cannot be read.
pub fn list(folder: &Path) -> impl Iterator<Item = PathBuf> + '_ {
    let entries = fs::read_dir(folder).into_iter().flatten();
    let entries = entries.map_while(Result::ok);
    entries.map(move |entry| folder.at(entry.file_name()))
}

/// Makes a folder that is a link, unless there is already something there: a folder of the player stays. The game can
/// start without it.
pub fn link_folder(link: &Path, target: &Path) {
    // the folder of ES can be on a disk whose letter has changed
    if cfg!(windows) && fs::read_link(link).is_ok_and(|old| !is_same(&old, target)) {
        let _ = os::remove_file(link);
    }
    if link.symlink_metadata().is_err() {
        let _ = fs::create_dir_all(target);
        let _ = fs::create_dir_all(parent(link));
        let _ = os::link_folder(target, link);
    }
}

fn is_same(a: &Path, b: &Path) -> bool {
    a.components().eq(b.components())
}

/// The same thing for a file. Windows often refuses the links: the file is then copied, again when it has changed.
pub fn link_file(link: &Path, target: &Path) {
    let is_there = link.symlink_metadata().is_ok();
    let is_old = || {
        let changed = |file: &Path| file.metadata()?.modified();
        matches!((changed(link), changed(target)), (Ok(link), Ok(target)) if link < target)
    };
    if is_there && cfg!(windows) && is_old() || !is_there && os::symlink(target, link).is_err() {
        let _ = fs::copy(target, link);
    }
}

/// Writes a file, and the folder it is in if needed. The old one stays whole until the new one is complete.
pub fn write(file: &Path, text: &[u8]) -> io::Result<()> {
    let folder = parent(file);
    if !folder.as_os_str().is_empty() {
        fs::create_dir_all(folder)?;
    }
    replace(file, text, Kind::Usual)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_paths_have_the_separator_of_es() {
        for (folder, name, whole) in [
            ("C:/ES RE/saves", "nes/a.srm", "C:/ES RE/saves/nes/a.srm"),
            ("/a/", "b", "/a/b"),
            ("", "b", "b"),
            ("/a", "", "/a/"),
        ] {
            let path = Path::new(folder).at(name);
            assert_eq!(path.to_str(), Some(whole));
        }
        if cfg!(windows) {
            let file = Path::new(r"C:/a\b.c\d.e");
            assert_eq!(bytes(parent(file)), br"C:/a\b.c");
            assert_eq!(bytes(parent(Path::new("E:/a.nes"))), b"E:/");
            assert_eq!(split_name(file), (&b"d"[..], &b".e"[..]));
            assert_eq!(Path::new("C:/a").at("D:/b"), Path::new("D:/b"));
        }
    }

    #[test]
    fn the_folder_is_before_the_last_slash() {
        for (file, folder) in [
            ("/roms/a", "/roms"),
            ("/roms/a/", "/roms/a"),
            ("/roms//a", "/roms"),
            ("/a", "/"),
            ("/", "/"),
            ("a", ""),
            ("", ""),
        ] {
            let found = bytes(parent(Path::new(file)));
            assert_eq!(found, folder.as_bytes(), "{file}");
        }
    }

    #[test]
    fn a_hidden_file_has_no_extension() {
        for (file, name, extension) in [
            ("/a.b/c.d.e", "c.d", ".e"),
            ("c.", "c", "."),
            ("/a/.c", ".c", ""),
            ("/a/..", "..", ""),
            ("/a.b/", "", ""),
        ] {
            let expected = (name.as_bytes(), extension.as_bytes());
            assert_eq!(split_name(Path::new(file)), expected, "{file}");
        }
    }
}
