//! Creates, renames and removes files and folders. The [`Cache`] forgets each path that changed, once it has.
//!
//! As everywhere in ES, nothing to remove or to rename is a success.

use crate::disk::{key, state, to_path, Cache, State};
use crate::files;
use crate::os;
use crate::path::parent;
use std::fs::{self, FileType};
use std::io::{self, ErrorKind};
use std::path::Path;

/// Changes the disk, and tells the cache if there is one.
#[derive(Clone, Copy)]
pub struct Changer<'a> {
    pub cache: Option<&'a Cache>,
}

/// The kind of a path itself, even if it is a link. Nothing if there is no such path.
fn kind(path: &[u8]) -> Option<FileType> {
    fs::symlink_metadata(to_path(path))
        .ok()
        .map(|info| info.file_type())
}

/// The system does not put a file in the place of a folder, nor the opposite. Windows does not even replace an empty folder.
fn must_leave(from: &[u8], to: &[u8]) -> bool {
    let is_folder = |path| kind(path).map(|kind| kind.is_dir());
    match (is_folder(from), is_folder(to)) {
        (Some(from), Some(to)) => from != to || (cfg!(windows) && to),
        _ => false,
    }
}

impl Changer<'_> {
    /// What is at this path, as the rest of ES sees it.
    pub fn state(self, path: &[u8]) -> State {
        self.cache
            .map_or_else(|| state(path), |cache| cache.state(path))
    }

    pub fn has(self, path: &[u8]) -> bool {
        self.state(path).exists
    }

    pub(crate) fn forget(self, path: &[u8]) {
        if let Some(cache) = self.cache {
            cache.forget(path);
        }
    }

    /// Creates a folder and the ones above it. A file with this name is enough too.
    pub fn create_folder(self, path: &[u8]) -> io::Result<()> {
        let path = key(path);
        if state(&path).exists {
            return Ok(());
        }
        if path.is_empty() {
            return Err(ErrorKind::NotFound.into());
        }
        let mut missing = Vec::new();
        let mut folder = &path[..];
        while !folder.is_empty() && !state(folder).exists {
            missing.push(folder);
            folder = parent(folder);
        }
        let result = os::create_folders(to_path(&path));
        missing.into_iter().for_each(|folder| self.forget(folder));
        result
    }

    /// Writes a file, in a folder that can be missing.
    pub fn write(self, path: &[u8], content: &[u8]) -> io::Result<()> {
        self.create_folder(parent(&key(path)))?;
        let result = fs::write(to_path(path), content);
        self.forget(path);
        result
    }

    fn remove_with(self, path: &[u8], remove: fn(&Path) -> io::Result<()>) -> io::Result<()> {
        let is_missing = kind(path).is_none();
        let result = remove(to_path(path));
        self.forget(path);
        if is_missing {
            return Ok(());
        }
        result
    }

    /// Removes an empty folder.
    pub fn remove_folder(self, path: &[u8]) -> io::Result<()> {
        self.remove_with(&key(path), |path| fs::remove_dir(path))
    }

    /// Removes a file, a link, or an empty folder.
    pub fn remove(self, path: &[u8]) -> io::Result<()> {
        let path = key(path);
        if kind(&path).is_some_and(|kind| kind.is_dir()) {
            return self.remove_folder(&path);
        }
        self.remove_with(&path, os::remove_file)
    }

    /// Removes all it can of a folder. The links in it are removed, but never what they lead to.
    pub fn empty_folder(self, path: &[u8]) {
        let path = key(path);
        let Ok(entries) = fs::read_dir(to_path(&path)) else {
            return;
        };
        // the whole list first: some disks forget entries while others are removed
        let entries: Vec<_> = entries.flatten().collect();
        for entry in entries {
            let entry_path = entry.path();
            let entry_path = &os::path_bytes(&entry_path);
            if entry.file_type().is_ok_and(|kind| kind.is_dir()) {
                self.empty_folder(entry_path);
            }
            let _ = self.remove(entry_path);
        }
        self.forget(&path);
    }

    /// Removes a folder with all it contains. If it is a link, only the link is removed. A file is left alone.
    pub fn remove_all(self, path: &[u8]) {
        let path = key(path);
        let Some(kind) = kind(&path) else {
            return;
        };
        if kind.is_dir() {
            self.empty_folder(&path);
        }
        if !kind.is_file() {
            let _ = self.remove(&path);
        }
    }

    /// Takes the place of a file at once: it is lost only if the renaming succeeds. With `overwrite`, an empty
    /// folder can take the place of a file, and a file the one of an empty folder.
    pub fn rename(self, from: &[u8], to: &[u8], overwrite: bool) -> io::Result<()> {
        let (from, to) = (key(from), key(to));
        let state = state(&from);
        if !state.exists {
            return Ok(());
        }
        let rename = || fs::rename(to_path(&from), to_path(&to));
        let mut result = rename();
        if overwrite && result.is_err() && must_leave(&from, &to) {
            result = self.remove(&to).and_then(|()| rename());
        }
        match self.cache {
            Some(cache) if state.is_folder => cache.clear(), // what it contains has moved too
            _ => {
                self.forget(&from);
                self.forget(&to);
            }
        }
        result
    }

    /// Copies a file, in a folder that is created if needed.
    pub fn copy(self, from: &[u8], to: &[u8]) -> io::Result<()> {
        let (from, to) = (key(from), key(to));
        if !state(&from).exists {
            return Ok(());
        }
        let _ = self.create_folder(parent(&to));
        let result = files::copy(to_path(&from), to_path(&to));
        self.forget(&to);
        result
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::disk::list;
    use crate::os::symlink;

    #[test]
    fn changes() {
        let base = std::env::temp_dir().join(format!("es-change-{}", std::process::id()));
        fs::create_dir_all(&base).unwrap();
        let base = &os::path_bytes(&base);
        let at = |name: &str| [&base[..], b"/", name.as_bytes()].concat();
        let cache = Cache::default();
        let changer = Changer {
            cache: Some(&cache),
        };
        let exists = |name: &str| {
            let state = cache.state(&at(name));
            assert_eq!(state, crate::disk::state(&at(name)));
            state.exists
        };
        let write = |name: &str| {
            fs::write(to_path(&at(name)), name).unwrap();
            cache.forget(&at(name));
        };

        assert!(!exists("a/b/c") && !exists("a"));
        changer.create_folder(&at("a/b/c/")).unwrap();
        assert!(exists("a/b/c") && exists("a"));
        changer.create_folder(&at("a/b/c")).unwrap();
        assert!(changer.create_folder(b"").is_err());

        write("a/file");
        write("other");
        assert!(changer.create_folder(&at("a/file/x")).is_err());
        changer.remove(&at("a/file/x")).unwrap();
        changer.remove_folder(&at("a/file/x")).unwrap();
        changer.rename(&at("a/file"), &at("other"), true).unwrap();
        assert!(!exists("a/file") && files::read_text(to_path(&at("other"))) == b"a/file");
        assert!(changer.rename(&at("other"), &at("a"), true).is_err());
        assert!(changer.rename(&at("other"), &at("none/x"), true).is_err());
        assert!(exists("other"));
        changer.rename(&at("other"), &at("a/b/c"), true).unwrap();
        assert!(cache.state(&at("a/b/c")).is_file);
        changer.rename(&at("none"), &at("a"), true).unwrap();

        list(&at("moved"), Some(&cache));
        assert!(!exists("moved/b/c"));
        changer.rename(&at("a"), &at("moved"), true).unwrap();
        assert!(exists("moved/b/c") && !exists("a/b/c"));

        changer.copy(&at("moved/b/c"), &at("new/copy")).unwrap();
        assert!(exists("new/copy"));
        assert!(changer.remove_folder(&at("new")).is_err());
        assert!(changer.remove_folder(&at("new/copy")).is_err());
        changer.remove_all(&at("new/copy"));
        assert!(exists("new/copy"));

        // what the links lead to is kept
        symlink(to_path(&at("new")), to_path(&at("moved/link"))).unwrap();
        symlink("none", to_path(&at("moved/b/broken"))).unwrap();
        symlink("moved", to_path(&at("link"))).unwrap();
        cache.clear();
        assert!(exists("link/link/copy") && exists("moved"));
        changer.remove_all(&at("link"));
        assert!(!exists("link") && exists("moved/b/c"));
        changer.remove_all(&at("moved"));
        assert!(!exists("moved") && exists("new/copy"));
        symlink("new", to_path(&at("link"))).unwrap();
        changer.empty_folder(&at("link"));
        cache.clear(); // it does not know that a file has two paths
        assert!(!exists("new/copy") && exists("new"));

        changer.remove(&at("link")).unwrap();
        changer.remove(&at("new")).unwrap();
        changer.remove(&at("new")).unwrap();
        fs::remove_dir(to_path(base)).unwrap();
    }
}
