//! The games downloaded from a `RomM` server: their paths are kept one per line in `downloaded.txt`, so a
//! game already on the device is not offered for download again. Each change rewrites the file atomically.

use crate::files::read_text;
use crate::replace::{replace, Kind};
use std::collections::BTreeSet;
use std::fs;
use std::path::Path;
use std::sync::{Mutex, MutexGuard, PoisonError};

static LOCK: Mutex<()> = Mutex::new(());

fn lock() -> MutexGuard<'static, ()> {
    LOCK.lock().unwrap_or_else(PoisonError::into_inner)
}

pub fn parse(data: &[u8]) -> BTreeSet<Vec<u8>> {
    data.split(|byte| *byte == b'\n')
        .filter(|line| !line.is_empty())
        .map(<[u8]>::to_vec)
        .collect()
}

pub fn format(paths: &BTreeSet<Vec<u8>>) -> Vec<u8> {
    let mut text = Vec::new();
    for path in paths {
        text.extend_from_slice(path);
        text.push(b'\n');
    }
    text
}

/// Adds or removes a path; the file is only written when the set changed.
pub fn record(file: &Path, path: &[u8], downloaded: bool) -> bool {
    let _guard = lock();
    let mut paths = parse(&read_text(file));
    let changed = if downloaded {
        paths.insert(path.to_vec())
    } else {
        paths.remove(path)
    };
    if !changed {
        return false;
    }
    let text = format(&paths);
    if let Some(parent) = file.parent() {
        let _ = fs::create_dir_all(parent);
    }
    replace(file, &text, Kind::Usual).is_ok()
}

pub fn has(file: &Path, path: &[u8]) -> bool {
    let _guard = lock();
    parse(&read_text(file)).contains(path)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn lines_are_sorted_and_empty_ones_ignored() {
        let parsed = parse(b"/b\n\n/a\n/a\n");
        assert_eq!(
            parsed.iter().map(Vec::as_slice).collect::<Vec<_>>(),
            [&b"/a"[..], b"/b"]
        );
        assert_eq!(format(&parsed), b"/a\n/b\n");
        assert_eq!(format(&BTreeSet::new()), b"");
        assert!(parse(b"").is_empty());
    }

    #[test]
    fn records_and_keeps_the_file() {
        let folder = std::env::temp_dir().join(format!("es-downloaded-{}", std::process::id()));
        let file = folder.join("downloaded.txt");
        assert!(!has(&file, b"/roms/a.zip"));
        assert!(record(&file, b"/roms/b.zip", true));
        assert!(record(&file, b"/roms/a.zip", true));
        assert!(!record(&file, b"/roms/a.zip", true));
        assert!(has(&file, b"/roms/a.zip"));
        assert!(!has(&file, b"/roms/c.zip"));
        assert_eq!(fs::read(&file).unwrap(), b"/roms/a.zip\n/roms/b.zip\n");
        assert!(record(&file, b"/roms/a.zip", false));
        assert!(!record(&file, b"/roms/a.zip", false));
        assert!(!has(&file, b"/roms/a.zip"));
        assert!(has(&file, b"/roms/b.zip"));
        assert_eq!(fs::read(&file).unwrap(), b"/roms/b.zip\n");
        fs::remove_dir_all(&folder).unwrap();
    }

    #[test]
    fn removes_the_last_line() {
        let folder =
            std::env::temp_dir().join(format!("es-downloaded-empty-{}", std::process::id()));
        let file = folder.join("nested/downloaded.txt");
        assert!(record(&file, b"/roms/only.zip", true));
        assert!(record(&file, b"/roms/only.zip", false));
        assert!(!has(&file, b"/roms/only.zip"));
        assert_eq!(fs::read(&file).unwrap(), b"");
        fs::remove_dir_all(&folder).unwrap();
    }
}
