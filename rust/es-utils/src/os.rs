//! What Linux and Windows do in their own way. The rest of the code uses this module, never `std::os`.
//!
//! ES keeps a path as bytes, in UTF-8, with `/` between the names. Windows accepts it, but gives `\` back: a whole path that
//! comes from the system goes through [`path_bytes`].

#[cfg(unix)]
mod unix;
#[cfg(unix)]
pub use unix::*;

#[cfg(windows)]
mod windows;
#[cfg(windows)]
pub use windows::*;

#[cfg(test)]
mod tests {
    use super::*;
    use std::ffi::OsStr;
    use std::fs::{self, File};
    use std::path::Path;

    #[test]
    fn paths_and_files() {
        let folder = std::env::temp_dir().join(format!("es-os-{}", std::process::id()));
        fs::create_dir_all(folder.join("é")).unwrap();
        let folder = canonicalize(&folder).unwrap();
        let bytes = path_bytes(&folder);
        assert!(!bytes.contains(&b'\\') && !bytes.starts_with(b"//?"));
        let name = OsStr::from_bytes("é/file".as_bytes());
        assert_eq!(name.as_bytes(), "é/file".as_bytes());

        let file = folder.join(name);
        fs::write(&file, b"0123456789").unwrap();
        let same = folder.join("é").join("..").join("é").join("file");
        assert!(file_id(&file).is_some() && file_id(&file) == file_id(&same));
        assert!(file_id(&folder).is_some() && file_id(&folder) != file_id(&file));
        assert!(file_id(&folder.join("none")).is_none());

        let mut part = [0; 4];
        let opened = File::open(&file).unwrap();
        opened.read_exact_at(&mut part, 3).unwrap();
        assert_eq!(&part, b"3456");
        assert!(opened.read_exact_at(&mut part, 8).is_err());
        assert_eq!(opened.read_at(&mut part, 8).unwrap(), 2);
        assert_eq!(opened.read_at(&mut part, 20).unwrap(), 0);

        let (changed, modified) = times(&fs::metadata(&file).unwrap());
        assert!(modified > 1_700_000_000 && changed >= modified);
        assert!(!Path::new(OsStr::from_bytes(b"\xFF")).exists());
        drop(opened);
        // the link goes away without what it shows
        let link = folder.join("link");
        link_folder(&folder.join("é"), &link).unwrap();
        fs::write(link.join("seen"), "").unwrap();
        remove_file(&link).unwrap();
        assert!(link.symlink_metadata().is_err() && folder.join("é/seen").is_file());
        fs::remove_dir_all(&folder).unwrap();
    }
}
