//! The files that describe the systems and their options, and what is needed to show a system.

use crate::disk::{self, Cache};
use crate::games_folder::Places;
use crate::path::file_name;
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
    /// Its folder is not there, and is not where ES can make it: a disk can be missing.
    NoFolder,
}

/// `needs_folder`: whether a system without games is left out, and has none on a server. `is_ready`: whether the chosen
/// folder of the games has something. It can be the empty place of a disk that is missing.
pub fn check(
    system: &Described,
    places: &Places,
    needs_folder: bool,
    exists: impl FnOnce(&[u8]) -> bool,
    is_ready: impl FnOnce() -> bool,
) -> Verdict {
    let texts = [system.name, system.folder, system.command];
    if !system.has_extensions || texts.iter().any(|text| text.is_empty()) {
        return Verdict::Incomplete;
    }
    if !needs_folder || exists(system.folder) {
        return Verdict::Load;
    }
    let can_make = if places.is_chosen(system.folder) {
        is_ready()
    } else {
        let inside = system.folder.strip_prefix(places.home);
        inside.is_some_and(|rest| rest.starts_with(b"/"))
    };
    if can_make {
        Verdict::MakeFolder
    } else {
        Verdict::NoFolder
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::path::generic;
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
    fn systems_to_load() {
        let mut system = Described {
            name: b"nes",
            folder: b"/home/me/ROMs/nes",
            command: b"play",
            has_extensions: true,
        };
        let verdict = |system: &Described, needs_folder, exists| {
            let places = Places {
                home: b"/home/me",
                chosen: b"/home/me/disk",
                usual: b"/home/me/ROMs",
            };
            check(system, &places, needs_folder, |_| exists, || false)
        };
        assert_eq!(verdict(&system, true, true), Verdict::Load);
        assert_eq!(verdict(&system, false, false), Verdict::Load);
        assert_eq!(verdict(&system, true, false), Verdict::MakeFolder);
        for folder in [&b"/home/meta/nes"[..], b"/home/me/disk/nes"] {
            system.folder = folder;
            assert_eq!(verdict(&system, true, false), Verdict::NoFolder);
        }
        system.command = b"";
        assert_eq!(verdict(&system, true, true), Verdict::Incomplete);

        let portable = Places {
            home: b"/app",
            chosen: b"",
            usual: b"/app/library/roms",
        };
        system.folder = b"/app/library/roms/nes";
        system.command = b"play";
        assert_eq!(
            check(&system, &portable, true, |_| false, || false),
            Verdict::MakeFolder
        );
        system.folder = b"/other/roms/nes";
        assert_eq!(
            check(&system, &portable, true, |_| false, || false),
            Verdict::NoFolder
        );
    }
}
