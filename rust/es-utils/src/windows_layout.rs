//! Moves the folders of the former flat Windows layout into the grouped folders of the portable layout.

use crate::case;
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

fn joined(parts: &[&[u8]]) -> Vec<u8> {
    parts.concat()
}

/// The folders of the grouped portable layout: library for the data, media for the pictures and sounds.
pub fn is_portable_layout(home: &[u8], data: &[u8], media: &[u8]) -> bool {
    data == joined(&[home, b"/library"]) && media == joined(&[home, b"/media"])
}

/// A folder or file moved by the migration.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Move {
    pub shown: Vec<u8>,
    pub source: Vec<u8>,
    pub destination: Vec<u8>,
}

/// The name and the destination of an entry of the former emulators folder.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct EmulatorMove {
    pub shown: Vec<u8>,
    pub destination: Vec<u8>,
}

/// The fixed places of the former flat layout and where they go, in the order they move.
pub fn fixed_moves(home: &[u8], library: &[u8], media: &[u8], cores: &[u8]) -> Vec<Move> {
    let entry = |shown: &[u8], source: Vec<u8>, destination: Vec<u8>| Move {
        shown: shown.to_vec(),
        source,
        destination,
    };
    vec![
        entry(
            b"ROMs",
            joined(&[home, b"/ROMs"]),
            joined(&[library, b"/roms"]),
        ),
        entry(
            b"bios",
            joined(&[home, b"/bios"]),
            joined(&[library, b"/bios"]),
        ),
        entry(
            b"saves",
            joined(&[home, b"/saves"]),
            joined(&[library, b"/saves"]),
        ),
        entry(
            b"screenshots",
            joined(&[home, b"/screenshots"]),
            joined(&[library, b"/screenshots"]),
        ),
        entry(
            b"gamelists",
            joined(&[home, b"/gamelists"]),
            joined(&[library, b"/gamelists"]),
        ),
        entry(
            b"collections",
            joined(&[home, b"/collections"]),
            joined(&[library, b"/collections"]),
        ),
        entry(
            b"recovery",
            joined(&[home, b"/recovery"]),
            joined(&[library, b"/recovery"]),
        ),
        entry(
            b"challenges",
            joined(&[home, b"/challenges"]),
            joined(&[library, b"/challenges"]),
        ),
        entry(
            b"challenges-history.json",
            joined(&[home, b"/challenges-history.json"]),
            joined(&[library, b"/challenges-history.json"]),
        ),
        entry(
            b"themes",
            joined(&[home, b"/themes"]),
            joined(&[media, b"/themes"]),
        ),
        entry(
            b"decorations",
            joined(&[home, b"/decorations"]),
            joined(&[media, b"/decorations"]),
        ),
        entry(
            b"shaders",
            joined(&[home, b"/shaders"]),
            joined(&[media, b"/shaders"]),
        ),
        entry(
            b"videofilters",
            joined(&[home, b"/videofilters"]),
            joined(&[media, b"/videofilters"]),
        ),
        entry(
            b"music",
            joined(&[home, b"/music"]),
            joined(&[media, b"/music"]),
        ),
        entry(
            b"sounds",
            joined(&[home, b"/sounds"]),
            joined(&[media, b"/sounds"]),
        ),
        entry(
            b"notice.pdf",
            joined(&[home, b"/notice.pdf"]),
            joined(&[media, b"/notice.pdf"]),
        ),
        entry(b"cores", joined(&[home, b"/cores"]), cores.to_vec()),
    ]
}

/// An entry of the former emulators folder, unless it is the standalone folder or the cores, which stay.
pub fn emulator_move(name: &[u8], standalone: &[u8]) -> Option<EmulatorMove> {
    let lower = case::lower(name);
    if lower == b"standalone" || lower == b"cores" {
        return None;
    }
    Some(EmulatorMove {
        shown: joined(&[b"emulators/", name]),
        destination: joined(&[standalone, b"/", name]),
    })
}

/// The line logged after moving a folder, or none when nothing changed.
pub fn move_log(home: &[u8], shown: &[u8], destination: &[u8], counts: Counts) -> Option<Vec<u8>> {
    if counts.moved == 0 && counts.kept == 0 && counts.failed == 0 {
        return None;
    }
    let prefix = joined(&[home, b"/"]);
    let target = destination
        .strip_prefix(prefix.as_slice())
        .unwrap_or(destination);
    let mut line = b"WindowsLayout: ".to_vec();
    line.extend_from_slice(shown);
    line.extend_from_slice(b" -> ");
    line.extend_from_slice(target);
    line.extend_from_slice(format!(" ({} moved", counts.moved).as_bytes());
    if counts.kept > 0 {
        line.extend_from_slice(format!(", {} kept in ", counts.kept).as_bytes());
        line.extend_from_slice(shown);
    }
    if counts.failed > 0 {
        line.extend_from_slice(format!(", {} failed", counts.failed).as_bytes());
    }
    line.push(b')');
    Some(line)
}

/// The settings that kept a former default folder, and the host that reads and writes them.
pub trait DefaultsHost {
    fn get(&self, setting: &[u8]) -> Vec<u8>;
    /// `getGenericPath(resolveRelativePath(written, "", true))`
    fn resolve(&self, written: &[u8]) -> Vec<u8>;
    fn set(&mut self, setting: &[u8], value: &[u8]);
    fn save(&mut self);
}

/// Clears the folder settings that pointed to the former flat default, and returns what to log. The settings are
/// saved once when one changed.
pub fn forget_chosen_defaults<H: DefaultsHost>(host: &mut H, home: &[u8]) -> Vec<Vec<u8>> {
    let chosen: [(&[u8], Vec<u8>); 4] = [
        (b"RomsFolder", joined(&[home, b"/ROMs"])),
        (b"BiosFolder", joined(&[home, b"/bios"])),
        (b"SavesFolder", joined(&[home, b"/saves"])),
        (b"ScreenshotsFolder", joined(&[home, b"/screenshots"])),
    ];
    let mut logs = Vec::new();
    let mut changed = false;
    for (setting, former) in chosen {
        let written = host.get(setting);
        if written.is_empty() {
            continue;
        }
        let resolved = host.resolve(&written);
        if case::lower(&resolved) != case::lower(&former) {
            continue;
        }
        host.set(setting, b"");
        changed = true;
        let mut line = b"WindowsLayout: ".to_vec();
        line.extend_from_slice(setting);
        line.extend_from_slice(b" follows the usual folder again");
        logs.push(line);
    }
    if changed {
        host.save();
    }
    logs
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

    fn text(bytes: Vec<u8>) -> String {
        String::from_utf8(bytes).unwrap()
    }

    #[test]
    fn portable_layout_and_moves() {
        assert!(is_portable_layout(
            b"/home/user",
            b"/home/user/library",
            b"/home/user/media"
        ));
        assert!(!is_portable_layout(
            b"/home/user",
            b"/home/user/library/",
            b"/home/user/media"
        ));
        assert!(!is_portable_layout(
            b"/home/user",
            b"/home/other/library",
            b"/home/user/media"
        ));
        assert!(!is_portable_layout(b"", b"library", b"media"));
        assert!(is_portable_layout(b"", b"/library", b"/media"));

        let moves = fixed_moves(b"/h", b"/h/library", b"/h/media", b"/cores");
        let shown: Vec<String> = moves.iter().map(|item| text(item.shown.clone())).collect();
        assert_eq!(
            shown,
            [
                "ROMs",
                "bios",
                "saves",
                "screenshots",
                "gamelists",
                "collections",
                "recovery",
                "challenges",
                "challenges-history.json",
                "themes",
                "decorations",
                "shaders",
                "videofilters",
                "music",
                "sounds",
                "notice.pdf",
                "cores"
            ]
        );
        assert_eq!(
            moves[0],
            Move {
                shown: b"ROMs".to_vec(),
                source: b"/h/ROMs".to_vec(),
                destination: b"/h/library/roms".to_vec()
            }
        );
        assert_eq!(moves[16].destination, b"/cores".to_vec());
        assert_eq!(
            moves[8].destination,
            b"/h/library/challenges-history.json".to_vec()
        );
        assert!(fixed_moves(b"", b"", b"", b"").len() == 17);
        assert_eq!(fixed_moves(b"", b"", b"", b"")[0].source, b"/ROMs".to_vec());
    }

    #[test]
    fn emulator_entries() {
        assert_eq!(
            emulator_move(b"standalone", b"/h/emulators/standalone"),
            None
        );
        assert_eq!(emulator_move(b"STANDALONE", b"/x"), None);
        assert_eq!(emulator_move(b"cores", b"/x"), None);
        assert_eq!(emulator_move(b"Cores", b"/x"), None);
        assert_eq!(
            emulator_move(b"dolphin", b"/h/emulators/standalone"),
            Some(EmulatorMove {
                shown: b"emulators/dolphin".to_vec(),
                destination: b"/h/emulators/standalone/dolphin".to_vec()
            })
        );
        assert_eq!(
            emulator_move(b"cores2", b""),
            Some(EmulatorMove {
                shown: b"emulators/cores2".to_vec(),
                destination: b"/cores2".to_vec()
            })
        );
        assert_eq!(
            emulator_move("é".as_bytes(), b"/x"),
            Some(EmulatorMove {
                shown: "emulators/é".as_bytes().to_vec(),
                destination: "/x/é".as_bytes().to_vec()
            })
        );
    }

    #[test]
    fn move_logs() {
        let counts = |moved, kept, failed| Counts {
            moved,
            kept,
            failed,
        };
        assert_eq!(
            move_log(b"/home/u", b"ROMs", b"/other/roms", counts(1, 0, 0)),
            Some(b"WindowsLayout: ROMs -> /other/roms (1 moved)".to_vec())
        );
        assert_eq!(
            move_log(
                b"/home/u",
                b"ROMs",
                b"/home/u/library/roms",
                counts(2, 3, 0)
            ),
            Some(b"WindowsLayout: ROMs -> library/roms (2 moved, 3 kept in ROMs)".to_vec())
        );
        assert_eq!(
            move_log(b"/home/u", b"ROMs", b"/home/u2/roms", counts(1, 1, 4)),
            Some(
                b"WindowsLayout: ROMs -> /home/u2/roms (1 moved, 1 kept in ROMs, 4 failed)"
                    .to_vec()
            )
        );
        assert_eq!(
            move_log(b"", b"/a", b"/b/c", counts(2, 0, 1)),
            Some(b"WindowsLayout: /a -> b/c (2 moved, 1 failed)".to_vec())
        );
        assert_eq!(move_log(b"/h", b"x", b"/h/y", counts(0, 0, 0)), None);
    }

    struct Defaults {
        values: std::collections::BTreeMap<Vec<u8>, Vec<u8>>,
        resolve: fn(&[u8]) -> Vec<u8>,
        calls: Vec<String>,
        saved: usize,
    }

    impl DefaultsHost for Defaults {
        fn get(&self, setting: &[u8]) -> Vec<u8> {
            self.values.get(setting).cloned().unwrap_or_default()
        }
        fn resolve(&self, written: &[u8]) -> Vec<u8> {
            (self.resolve)(written)
        }
        fn set(&mut self, setting: &[u8], value: &[u8]) {
            self.calls.push(format!(
                "set:{}={}",
                String::from_utf8_lossy(setting),
                String::from_utf8_lossy(value)
            ));
            self.values.insert(setting.to_vec(), value.to_vec());
        }
        fn save(&mut self) {
            self.saved += 1;
        }
    }

    #[test]
    fn chosen_defaults_are_forgotten() {
        let mut host = Defaults {
            values: [
                (b"RomsFolder".to_vec(), b"/home/u/roms".to_vec()),
                (b"BiosFolder".to_vec(), b"/home/u/bios".to_vec()),
                (b"SavesFolder".to_vec(), b"/other/saves".to_vec()),
                (
                    b"ScreenshotsFolder".to_vec(),
                    b"/home/u/screenshots".to_vec(),
                ),
            ]
            .into_iter()
            .collect(),
            resolve: |written| String::from_utf8_lossy(written).to_uppercase().into_bytes(),
            calls: Vec::new(),
            saved: 0,
        };
        // The resolver uppercases, and the comparison ignores case too.
        let logs = forget_chosen_defaults(&mut host, b"/home/u");
        assert_eq!(
            logs,
            [
                b"WindowsLayout: RomsFolder follows the usual folder again".to_vec(),
                b"WindowsLayout: BiosFolder follows the usual folder again".to_vec(),
                b"WindowsLayout: ScreenshotsFolder follows the usual folder again".to_vec(),
            ]
        );
        assert_eq!(host.values[b"RomsFolder".as_slice()], b"");
        assert_eq!(host.values[b"BiosFolder".as_slice()], b"");
        assert_eq!(host.values[b"SavesFolder".as_slice()], b"/other/saves");
        assert_eq!(host.values[b"ScreenshotsFolder".as_slice()], b"");
        assert_eq!(host.saved, 1);
        assert_eq!(host.calls.len(), 3);

        let mut unchanged = Defaults {
            values: [(b"RomsFolder".to_vec(), b"/elsewhere".to_vec())]
                .into_iter()
                .collect(),
            resolve: |written| written.to_vec(),
            calls: Vec::new(),
            saved: 0,
        };
        assert!(forget_chosen_defaults(&mut unchanged, b"/home/u").is_empty());
        assert_eq!(unchanged.saved, 0);
        assert_eq!(unchanged.calls.len(), 0);

        let mut empty = Defaults {
            values: [(b"RomsFolder".to_vec(), Vec::new())].into_iter().collect(),
            resolve: |_| panic!("not resolved when empty"),
            calls: Vec::new(),
            saved: 0,
        };
        assert!(forget_chosen_defaults(&mut empty, b"/home/u").is_empty());
        assert_eq!(empty.saved, 0);
        assert_eq!(empty.calls.len(), 0);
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
