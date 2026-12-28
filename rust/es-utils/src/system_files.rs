//! The files that describe the systems and their options, and what is needed to show a system.

use crate::disk::{self, Cache};
use crate::path::{file_name, generic, normalize};
use std::collections::HashSet;

/// The files that add to the main one: `es_systems_*.cfg` for the prefix `es_systems_`. A folder is only read once.
pub fn additions(folders: &[&[u8]], prefix: &[u8], cache: Option<&Cache>) -> Vec<Vec<u8>> {
    let mut read = HashSet::new();
    let folders = folders.iter().filter(|folder| read.insert(**folder));
    let files = folders.flat_map(|folder| disk::list(folder, cache));
    files
        .map(|file| file.path)
        .filter(|path| {
            let name = file_name(path);
            name.starts_with(prefix) && name.ends_with(b".cfg")
        })
        .collect()
}

/// The folder of the games, where `~` is the home folder.
pub fn games_folder(written: &[u8], home: &[u8]) -> Vec<u8> {
    let path = generic(written);
    match path.strip_prefix(b"~") {
        Some(rest) => normalize(&generic(&[home, rest].concat())).into_owned(),
        None => path.into_owned(),
    }
}

/// What `es_systems.cfg` has to say of a system.
pub struct Described<'a> {
    pub name: &'a [u8],
    pub folder: &'a [u8],
    pub command: &'a [u8],
    pub has_extensions: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Verdict {
    Load,
    /// Its folder has to be made first.
    MakeFolder,
    /// It has no name, extension, folder or command.
    Incomplete,
    /// Its folder is not there, and is not in the home folder: a drive can be missing.
    NoFolder,
}

/// `needs_folder`: whether a system without games is left out, and has none on a server.
pub fn check(
    system: &Described,
    home: &[u8],
    needs_folder: bool,
    exists: impl FnOnce(&[u8]) -> bool,
) -> Verdict {
    let texts = [system.name, system.folder, system.command];
    if !system.has_extensions || texts.iter().any(|text| text.is_empty()) {
        return Verdict::Incomplete;
    }
    if !needs_folder || exists(system.folder) {
        return Verdict::Load;
    }
    let inside = system.folder.strip_prefix(home);
    if inside.is_some_and(|rest| rest.starts_with(b"/")) {
        Verdict::MakeFolder
    } else {
        Verdict::NoFolder
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    #[test]
    fn additional_files() {
        let folder = std::env::temp_dir().join(format!("es-system-files-{}", std::process::id()));
        for name in ["a", "b"] {
            fs::create_dir_all(folder.join(name)).unwrap();
        }
        for name in [
            "a/es_systems_ps3.cfg",
            "a/es_systems.cfg",
            "a/es_systems_ps3.cfg.old",
            "a/.es_systems_x.cfg",
            "b/es_systems_wii.cfg",
            "b/es_features_wii.cfg",
        ] {
            fs::write(folder.join(name), "").unwrap();
        }
        let [a, b, none] = ["a", "b", "none"].map(|name| {
            let path = folder.join(name);
            generic(&crate::os::path_bytes(&path)).into_owned()
        });
        let found = additions(&[&a, &none, &b, &a], b"es_systems_", None);
        fs::remove_dir_all(&folder).unwrap();
        assert_eq!(
            found,
            [
                [&a[..], b"/es_systems_ps3.cfg"].concat(),
                [&b[..], b"/es_systems_wii.cfg"].concat()
            ]
        );
    }

    #[test]
    fn folders_of_games() {
        for (written, folder) in [
            ("~/ROMs//nes/", "/home/me/ROMs/nes"),
            ("~\\ROMs\\nes", "/home/me/ROMs/nes"),
            ("~/a/../b", "/home/me/b"),
            ("/a/../b", "/a/../b"),
            ("", ""),
        ] {
            let found = games_folder(written.as_bytes(), b"/home/me");
            assert_eq!(found, folder.as_bytes(), "{written}");
        }
    }

    #[test]
    fn systems_to_load() {
        let mut system = Described {
            name: b"nes",
            folder: b"/home/me/ROMs/nes",
            command: b"play",
            has_extensions: true,
        };
        let verdict = |system: &Described, needs_folder, exists| {
            check(system, b"/home/me", needs_folder, |_| exists)
        };
        assert_eq!(verdict(&system, true, true), Verdict::Load);
        assert_eq!(verdict(&system, false, false), Verdict::Load);
        assert_eq!(verdict(&system, true, false), Verdict::MakeFolder);
        system.folder = b"/home/meta/nes";
        assert_eq!(verdict(&system, true, false), Verdict::NoFolder);
        system.command = b"";
        assert_eq!(verdict(&system, true, true), Verdict::Incomplete);
    }
}
