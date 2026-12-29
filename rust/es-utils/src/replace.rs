//! Replaces files. The old one stays whole until the new one is complete, even if the disk is full.

use crate::os::{self, OsStrExt};
use std::ffi::OsStr;
use std::fs;
use std::io::{self, ErrorKind, Write};
use std::path::Path;

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    /// It has passwords: only its owner can read it.
    Private,
    /// It keeps its owner and its rights.
    Usual,
    /// As `Usual`, for a file written often, that can be lost if the power goes off.
    Temporary,
}

fn write_new(path: &Path, text: &[u8], kind: Kind, old: Option<&fs::Metadata>) -> io::Result<()> {
    let mut file = os::create_new(path, kind == Kind::Private)?;
    if let Some(old) = old.filter(|_| kind != Kind::Private) {
        os::keep_rights(&file, old);
    }
    file.write_all(text)?;
    if kind != Kind::Temporary {
        file.sync_all()?;
    }
    Ok(())
}

pub fn replace(path: &Path, text: &[u8], kind: Kind) -> io::Result<()> {
    let path = &os::canonicalize(path).unwrap_or(path.into()); // a link stays a link
    let new_path = [&os::path_bytes(path), &b".tmp"[..]].concat();
    let new_path = Path::new(OsStr::from_bytes(&new_path));

    let old = fs::metadata(path).ok();
    let _ = fs::remove_file(new_path); // left by an interrupted writing, with other rights perhaps
    let result = match write_new(new_path, text, kind, old.as_ref()) {
        // a file mounted alone cannot be replaced, only written
        Ok(()) => fs::rename(new_path, path).or_else(|_| fs::write(path, text)),
        // nor one in a folder where nothing can be added
        Err(error) if error.kind() == ErrorKind::PermissionDenied && old.is_some() => {
            fs::write(path, text)
        }
        Err(error) => Err(error),
    };
    let _ = fs::remove_file(new_path);
    result
}

#[cfg(all(test, unix))]
mod tests {
    use super::*;
    use std::fs::Permissions;
    use std::os::unix::fs::{MetadataExt, PermissionsExt};

    #[test]
    fn rights_and_links() {
        let folder = std::env::temp_dir().join(format!("es-replace-{}", std::process::id()));
        fs::create_dir_all(&folder).unwrap();
        let (path, link) = (folder.join("file"), folder.join("link"));
        let mode = |path: &Path| fs::metadata(path).unwrap().mode() & 0o777;

        replace(&path, b"one", Kind::Usual).unwrap();
        fs::set_permissions(&path, Permissions::from_mode(0o640)).unwrap();
        std::os::unix::fs::symlink(&path, &link).unwrap();
        for kind in [Kind::Usual, Kind::Temporary] {
            replace(&link, b"two", kind).unwrap();
            assert_eq!(fs::read(&path).unwrap(), b"two");
            assert_eq!(mode(&path), 0o640);
            assert!(fs::symlink_metadata(&link).unwrap().is_symlink());
        }
        replace(&path, b"three", Kind::Private).unwrap();
        assert_eq!(mode(&path), 0o600);
        assert_eq!(fs::read_dir(&folder).unwrap().count(), 2);
        assert!(replace(&folder.join("none/file"), b"", Kind::Usual).is_err());
        fs::remove_dir_all(&folder).unwrap();
    }
}
