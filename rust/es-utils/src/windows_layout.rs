//! Moves the folders of the former flat Windows layout into the grouped folders of the portable layout.

use crate::disk::to_path;
use std::fs;
use std::path::Path;

/// What a move did.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Counts {
    /// Entries moved to the destination
    pub moved: u64,
    /// Entries left in the source because the destination already has that name
    pub kept: u64,
    /// Entries that could not be moved
    pub failed: u64,
}

fn count(path: &Path) -> u64 {
    let Ok(info) = fs::symlink_metadata(path) else {
        return 0;
    };
    if !info.is_dir() {
        return 1;
    }
    let mut total = 1;
    if let Ok(entries) = fs::read_dir(path) {
        for entry in entries.flatten() {
            total += count(&entry.path());
        }
    }
    total
}

fn merge_path(source: &Path, destination: &Path, counts: &mut Counts) {
    let Ok(info) = fs::symlink_metadata(source) else {
        return;
    };
    let existing = fs::symlink_metadata(destination).ok();

    if info.is_dir() && existing.as_ref().is_none_or(|other| other.is_dir()) {
        if existing.is_none() && source != destination {
            if let Some(parent) = destination.parent() {
                if fs::create_dir_all(parent).is_err() {
                    counts.failed += 1;
                    return;
                }
            }
            let entries = count(source);
            if fs::rename(source, destination).is_ok() {
                counts.moved += entries;
                return;
            }
            if fs::create_dir_all(destination).is_err() {
                counts.failed += 1;
                return;
            }
        }

        let Ok(entries) = fs::read_dir(source) else {
            counts.failed += 1;
            return;
        };
        for entry in entries.flatten() {
            let child = entry.path();
            let target = destination.join(entry.file_name());
            merge_path(&child, &target, counts);
        }
        let _ = fs::remove_dir(source); // only when empty: a conflict leaves the source in place
        return;
    }

    if existing.is_some() {
        counts.kept += 1;
        return;
    }
    if let Some(parent) = destination.parent() {
        if fs::create_dir_all(parent).is_err() {
            counts.failed += 1;
            return;
        }
    }
    if fs::rename(source, destination).is_ok() {
        counts.moved += 1;
    } else {
        counts.failed += 1;
    }
}

/// Moves what `source` holds into `destination`, never overwriting a file that is already there. Empty folders of
/// `source` are removed, folders that still hold a conflicting entry stay next to it. Doing it twice changes nothing.
pub fn merge(source: &[u8], destination: &[u8]) -> Counts {
    let mut counts = Counts::default();
    if source.is_empty() || destination.is_empty() {
        return counts;
    }
    merge_path(to_path(source), to_path(destination), &mut counts);
    counts
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;
    use std::path::PathBuf;

    fn folder(name: &str) -> PathBuf {
        let folder =
            std::env::temp_dir().join(format!("es-windows-layout-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        fs::create_dir_all(&folder).unwrap();
        folder
    }

    fn path(folder: &Path) -> Vec<u8> {
        crate::os::path_bytes(folder).into_owned()
    }

    #[test]
    fn moves_a_new_folder() {
        let root = folder("new");
        let source = root.join("ROMs");
        let destination = root.join("library/roms");
        fs::create_dir_all(source.join("nes")).unwrap();
        fs::write(source.join("nes/a.nes"), "a").unwrap();
        assert!(fs::read(root.join("library/roms/nes/a.nes").as_path()).is_err());

        let counts = merge(&path(&source), &path(&destination));
        assert_eq!(
            counts,
            Counts {
                moved: 3,
                kept: 0,
                failed: 0
            }
        );
        assert!(!source.exists());
        assert_eq!(
            fs::read_to_string(destination.join("nes/a.nes")).unwrap(),
            "a"
        );
        fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn keeps_both_when_a_file_exists() {
        let root = folder("merge");
        let source = root.join("themes");
        let destination = root.join("media/themes");
        fs::create_dir_all(source.join("sub")).unwrap();
        fs::create_dir_all(destination.join("sub")).unwrap();
        fs::create_dir_all(source.join("empty")).unwrap();
        fs::write(source.join("only-source.txt"), "new").unwrap();
        fs::write(destination.join("only-destination.txt"), "old").unwrap();
        fs::write(source.join("same.txt"), "source").unwrap();
        fs::write(destination.join("same.txt"), "destination").unwrap();
        fs::write(source.join("sub/one.txt"), "one").unwrap();
        fs::write(source.join("sub/two.txt"), "source two").unwrap();
        fs::write(destination.join("sub/two.txt"), "destination two").unwrap();

        let counts = merge(&path(&source), &path(&destination));
        assert_eq!(
            counts,
            Counts {
                moved: 3,
                kept: 2,
                failed: 0
            }
        );
        assert_eq!(
            fs::read_to_string(destination.join("only-source.txt")).unwrap(),
            "new"
        );
        assert_eq!(
            fs::read_to_string(destination.join("only-destination.txt")).unwrap(),
            "old"
        );
        assert_eq!(
            fs::read_to_string(destination.join("same.txt")).unwrap(),
            "destination"
        );
        assert_eq!(
            fs::read_to_string(source.join("same.txt")).unwrap(),
            "source"
        );
        assert_eq!(
            fs::read_to_string(destination.join("sub/one.txt")).unwrap(),
            "one"
        );
        assert_eq!(
            fs::read_to_string(destination.join("sub/two.txt")).unwrap(),
            "destination two"
        );
        assert_eq!(
            fs::read_to_string(source.join("sub/two.txt")).unwrap(),
            "source two"
        );
        assert!(!source.join("empty").exists());

        let again = merge(&path(&source), &path(&destination));
        assert_eq!(again.moved, 0);
        assert_eq!(again.kept, 2);
        assert_eq!(again.failed, 0);
        assert_eq!(
            fs::read_to_string(source.join("same.txt")).unwrap(),
            "source"
        );
        fs::remove_dir_all(root).unwrap();
    }

    #[test]
    fn nothing_or_a_file_conflict() {
        let root = folder("conflict");
        let source = root.join("saves");
        let destination = root.join("library/saves");
        assert_eq!(
            merge(&path(&source), &path(&destination)),
            Counts::default()
        );

        fs::create_dir_all(&source).unwrap();
        fs::write(source.join("a.srm"), "a").unwrap();
        fs::create_dir_all(&destination).unwrap();
        fs::write(destination.join("a.srm"), "b").unwrap();
        let counts = merge(&path(&source), &path(&destination));
        assert_eq!(
            counts,
            Counts {
                moved: 0,
                kept: 1,
                failed: 0
            }
        );
        assert!(source.join("a.srm").exists());
        assert_eq!(fs::read_to_string(destination.join("a.srm")).unwrap(), "b");
        fs::remove_dir_all(root).unwrap();
    }
}
