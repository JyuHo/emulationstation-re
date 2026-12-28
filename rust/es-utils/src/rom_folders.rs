//! The standard folders of the systems in the ROMs folder, named as Batocera and RetroBat do.
//! The list is in rom_folders.txt: one name per line, lines starting with # are ignored.

use crate::disk::to_path;
use crate::files;
use crate::path::combine;
use std::collections::HashSet;
use std::fs;

fn line_of(raw: &[u8]) -> &[u8] {
    let mut start = 0;
    let mut end = raw.len();
    while start < end && raw[start].is_ascii_whitespace() {
        start += 1;
    }
    while end > start && raw[end - 1].is_ascii_whitespace() {
        end -= 1;
    }
    &raw[start..end]
}

/// The folder names of the list: comments, empty lines and repetitions are left out. A name with a path
/// separator is ignored.
pub fn parse(list: &[u8]) -> Vec<Vec<u8>> {
    let mut seen = HashSet::new();
    let mut folders = Vec::new();
    for raw in list.split(|&byte| byte == b'\n') {
        let name = line_of(raw);
        if name.is_empty() || name.starts_with(b"#") {
            continue;
        }
        if name.iter().any(|byte| matches!(byte, b'/' | b'\\')) || name == b"." || name == b".." {
            continue;
        }
        if seen.insert(name.to_vec()) {
            folders.push(name.to_vec());
        }
    }
    folders
}

fn is_dir(path: &[u8]) -> bool {
    fs::symlink_metadata(to_path(path)).is_ok_and(|info| info.is_dir())
}

/// Moves an old `segacd` folder to `megacd` when the latter does not exist yet. Never replaces anything.
fn migrate_segacd(roms_folder: &[u8]) {
    let old = combine(roms_folder, b"segacd");
    let new = combine(roms_folder, b"megacd");
    if is_dir(&old) && fs::symlink_metadata(to_path(&new)).is_err() {
        let _ = fs::rename(to_path(&old), to_path(&new));
    }
}

/// Creates the folders that are missing under `roms_folder`, without touching existing ones. Gives back the
/// paths that could not be created.
pub fn create(roms_folder: &[u8], list: &[u8]) -> Vec<Vec<u8>> {
    let folders = parse(list);
    if roms_folder.is_empty() {
        return Vec::new();
    }
    if folders.iter().any(|name| name == b"megacd") {
        migrate_segacd(roms_folder);
    }
    let mut failed = Vec::new();
    for name in folders {
        let path = combine(roms_folder, &name);
        if fs::create_dir_all(to_path(&path)).is_err() {
            failed.push(path);
        }
    }
    failed
}

/// [`create`] with the list read from `list_file`; an unreadable file gives no folder.
pub fn create_from_file(roms_folder: &[u8], list_file: &[u8]) -> Vec<Vec<u8>> {
    if roms_folder.is_empty() {
        return Vec::new();
    }
    create(roms_folder, &files::read_text(to_path(list_file)))
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::path::{Path, PathBuf};

    fn text(name: &[u8]) -> &str {
        std::str::from_utf8(name).unwrap()
    }

    fn temp_folder(name: &str) -> PathBuf {
        let folder =
            std::env::temp_dir().join(format!("es-rom-folders-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        fs::create_dir_all(&folder).unwrap();
        folder
    }

    fn bytes(path: &Path) -> Vec<u8> {
        crate::os::path_bytes(path).into_owned()
    }

    #[test]
    fn reads_the_list() {
        let parsed = parse(b"# Standard folders\r\n\n  nes  \nsnes\nnes\n# comment\n../outside\nbad/name\nsnes\r\n");
        let names: Vec<&str> = parsed.iter().map(|name| text(name)).collect();
        assert_eq!(names, ["nes", "snes"]);
        assert!(parse(b"# only a comment\n\n").is_empty());
    }

    #[test]
    fn creates_the_missing_folders() {
        let root = temp_folder("create");
        let roms = root.join("roms");
        fs::create_dir_all(roms.join("nes")).unwrap();
        fs::write(roms.join("nes/game.nes"), "game").unwrap();
        fs::write(roms.join("snes"), "a file blocks the folder").unwrap();

        let list = b"# list\nnes\nsnes\nsteam\nnes\n";
        let failed = create(&bytes(&roms), list);
        assert_eq!(failed, vec![combine(&bytes(&roms), b"snes")]);
        assert_eq!(
            fs::read_to_string(roms.join("nes/game.nes")).unwrap(),
            "game"
        );
        assert_eq!(
            fs::read_to_string(roms.join("snes")).unwrap(),
            "a file blocks the folder"
        );
        assert!(is_dir(&bytes(&roms.join("steam"))));

        // doing it again changes nothing
        let failed = create(&bytes(&roms), list);
        assert_eq!(failed, vec![combine(&bytes(&roms), b"snes")]);
        fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn moves_an_old_segacd_folder() {
        let root = temp_folder("segacd");
        let roms = root.join("roms");
        fs::create_dir_all(roms.join("segacd")).unwrap();
        fs::write(roms.join("segacd/game.cue"), "game").unwrap();
        let list = b"megacd\nnes\n";
        assert!(create(&bytes(&roms), list).is_empty());
        assert!(!roms.join("segacd").exists());
        assert_eq!(
            fs::read_to_string(roms.join("megacd/game.cue")).unwrap(),
            "game"
        );
        assert!(is_dir(&bytes(&roms.join("nes"))));

        // when both exist, nothing is replaced or removed
        let other = temp_folder("segacd-both");
        let both = other.join("roms");
        fs::create_dir_all(both.join("segacd")).unwrap();
        fs::create_dir_all(both.join("megacd")).unwrap();
        fs::write(both.join("segacd/old.cue"), "old").unwrap();
        fs::write(both.join("megacd/new.cue"), "new").unwrap();
        assert!(create(&bytes(&both), list).is_empty());
        assert_eq!(
            fs::read_to_string(both.join("segacd/old.cue")).unwrap(),
            "old"
        );
        assert_eq!(
            fs::read_to_string(both.join("megacd/new.cue")).unwrap(),
            "new"
        );
        fs::remove_dir_all(root).unwrap();
        fs::remove_dir_all(other).unwrap();
    }
}
