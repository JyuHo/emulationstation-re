// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! The files around a game, for all the emulators.

use crate::launch::{bytes, path};
use es_utils::replace::{replace, Kind};
use std::path::{Path, PathBuf};
use std::{fs, io};

/// The folder of a path, as `parent_path` of C++: what is before the last "/". That of "/roms/a/" is "/roms/a".
pub fn parent(file: &Path) -> &Path {
    let text = bytes(file);
    let Some(end) = text.iter().rposition(|c| *c == b'/') else {
        return Path::new("");
    };
    let end = text[..end].iter().rposition(|c| *c != b'/');
    path(&text[..end.map_or(1, |end| end + 1)])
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
pub fn list(folder: &Path) -> impl Iterator<Item = PathBuf> {
    let entries = fs::read_dir(folder).into_iter().flatten();
    entries.map_while(Result::ok).map(|entry| entry.path())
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
}
