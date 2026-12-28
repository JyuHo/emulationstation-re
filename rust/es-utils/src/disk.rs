//! What exists on the disk, and a cache of it: ES looks for the images and the videos of thousands of games.

use crate::os::{self, OsStrExt};
use crate::path::{file_name, generic, is_drive, parent};
use std::borrow::Cow;
use std::collections::HashMap;
use std::ffi::OsStr;
use std::fs::{self, FileType};
use std::hash::{BuildHasher, RandomState};
use std::io;
use std::path::Path;
use std::sync::{PoisonError, RwLock, RwLockReadGuard, RwLockWriteGuard};

/// What a path is. A link is what it points to, but one that was found in a folder is known to be a link.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct State {
    pub exists: bool,
    pub is_folder: bool,
    pub is_file: bool,
    pub is_link: bool,
}

impl State {
    fn new(kind: FileType) -> Self {
        Self {
            exists: true,
            is_folder: kind.is_dir(),
            is_file: kind.is_file(),
            is_link: kind.is_symlink(),
        }
    }

    fn of(path: &[u8]) -> Self {
        fs::metadata(to_path(path))
            .map_or_else(|_| Self::default(), |info| Self::new(info.file_type()))
    }
}

pub(crate) fn to_path(path: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(path))
}

/// A file or a folder found in a folder.
#[derive(Debug, PartialEq, Eq)]
pub struct Item {
    pub path: Vec<u8>,
    pub is_folder: bool,
    pub is_link: bool,
}

pub fn is_hidden(path: &[u8]) -> bool {
    file_name(&generic(path)).starts_with(b".")
}

/// The answers of the disk, that several threads can ask for.
///
/// Files that do not exist are kept too. Once a folder was listed, what is not in the list does not exist.
#[derive(Default)]
pub struct Cache {
    /// By the hashes of the generic paths
    states: RwLock<HashMap<u64, State>>,
    hasher: RandomState,
}

/// The generic path, but the root keeps its `/`, and so does the one of a disk of Windows.
pub(crate) fn key(path: &[u8]) -> Cow<'_, [u8]> {
    let key = generic(path);
    if key.is_empty() && !path.is_empty() {
        return Cow::Borrowed(b"/");
    }
    if is_drive(&key) {
        return Cow::Owned([&key, &b"/"[..]].concat());
    }
    key
}

impl Cache {
    fn hash(&self, path: &[u8]) -> u64 {
        self.hasher.hash_one(path)
    }

    /// The place that tells that the folder was listed.
    fn hash_list(&self, folder: &[u8]) -> u64 {
        self.hasher.hash_one((folder, "listed"))
    }

    fn read(&self) -> RwLockReadGuard<'_, HashMap<u64, State>> {
        self.states.read().unwrap_or_else(PoisonError::into_inner)
    }

    fn write(&self) -> RwLockWriteGuard<'_, HashMap<u64, State>> {
        self.states.write().unwrap_or_else(PoisonError::into_inner)
    }

    /// Looks at the disk only if the answer is not known.
    pub fn state(&self, path: &[u8]) -> State {
        let key = key(path);
        let hash = self.hash(&key);
        let list = self.hash_list(parent(&key));
        {
            let states = self.read();
            if let Some(state) = states.get(&hash) {
                return *state;
            }
            // the folder of a relative path is not the root, though both are empty
            let has_folder = key.starts_with(b"/") || !parent(&key).is_empty();
            if has_folder && !key.ends_with(b"/") && states.contains_key(&list) {
                return State::default();
            }
        }
        // the disk can be slow: other threads must not wait for it
        let end = path.iter().rposition(|byte| *byte != b'/');
        let end = end.filter(|_| !key.ends_with(b"/"));
        let state = State::of(end.map_or(&key, |end| &path[..=end]));
        *self.write().entry(hash).or_insert(state)
    }

    /// Looks at the disk, and keeps the answer.
    pub fn refresh(&self, path: &[u8]) -> State {
        let state = state(path);
        self.write().insert(self.hash(&key(path)), state);
        state
    }

    /// Forgets a path, and that the folders above it were listed.
    pub fn forget(&self, path: &[u8]) {
        let key = key(path);
        let mut states = self.write();
        states.remove(&self.hash(&key));
        let mut folder = parent(&key);
        loop {
            states.remove(&self.hash_list(folder));
            if folder.is_empty() {
                break;
            }
            folder = parent(folder);
        }
    }

    pub fn clear(&self) {
        self.write().clear();
    }

    /// Keeps a list at once: a file of the folder is never thought to be missing.
    fn add_list(&self, folder: &[u8], items: &[(Item, State)]) {
        let mut states = self.write();
        states.insert(self.hash_list(folder), State::default());
        for (item, state) in items {
            states.insert(self.hash(&item.path), *state);
        }
    }
}

/// Looks at the disk, without a cache.
pub fn state(path: &[u8]) -> State {
    State::of(&key(path))
}

/// Whether the folder is there and is not empty: the place of a disk stays when it is taken away.
pub fn has_something(folder: &[u8]) -> bool {
    let place = key(folder);
    !place.is_empty() && fs::read_dir(to_path(&place)).is_ok_and(|mut files| files.next().is_some())
}

/// What is in a folder, in the order of the disk. Empty if the folder cannot be read.
pub fn list(folder: &[u8], cache: Option<&Cache>) -> Vec<Item> {
    if folder.is_empty() {
        return Vec::new();
    }
    let place = key(folder);
    let folder = generic(folder);
    let read = || -> io::Result<Vec<(Item, State)>> {
        let mut items = Vec::new();
        for entry in fs::read_dir(to_path(&place))? {
            let Ok(entry) = entry else { break };
            let path = [&folder, &b"/"[..], entry.file_name().as_bytes()].concat();
            let mut state = entry
                .file_type()
                .map_or_else(|_| State::of(&path), State::new);
            state.exists = true;
            if state.is_link {
                state.is_folder = State::of(&path).is_folder;
            }
            let path = generic(&path).into_owned();
            let item = Item {
                path,
                is_folder: state.is_folder,
                is_link: state.is_link,
            };
            items.push((item, state));
        }
        Ok(items)
    };
    let items = read();
    if let Some(cache) = cache {
        cache.add_list(&folder, items.as_deref().unwrap_or_default());
    }
    let items = items.unwrap_or_default();
    items.into_iter().map(|(item, _)| item).collect()
}

/// Whether a link found by [`walk`] leads to a folder that contains it.
fn is_loop(link: &[u8]) -> bool {
    let id = |path: &[u8]| os::file_id(to_path(&key(path)));
    let target = id(link);
    let mut folder = parent(link);
    while !folder.is_empty() {
        if id(folder) == target {
            return true;
        }
        folder = parent(folder);
    }
    id(b"/") == target
}

/// Gives what is in a folder and in the ones below: each folder comes just before what it contains. A link to
/// a folder that contains it is given, but not followed.
pub fn walk(folder: &[u8], hidden: bool, cache: Option<&Cache>, add: &mut dyn FnMut(&Item)) {
    for item in list(folder, cache) {
        if hidden || !is_hidden(&item.path) {
            add(&item);
            if item.is_folder && !(item.is_link && is_loop(&item.path)) {
                walk(&item.path, hidden, cache, add);
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::os::symlink;
    use std::path::PathBuf;
    use std::sync::atomic::{AtomicBool, Ordering};

    fn folder(name: &str) -> PathBuf {
        let folder = std::env::temp_dir().join(format!("es-disk-{name}-{}", std::process::id()));
        fs::create_dir_all(&folder).unwrap();
        folder
    }

    fn bytes(path: &Path) -> Vec<u8> {
        os::path_bytes(path).into_owned()
    }

    #[test]
    fn known_answers() {
        let folder = folder("known");
        let (file, other) = (folder.join("file"), folder.join("other"));
        let cache = Cache::default();
        assert!(!cache.state(&bytes(&file)).exists);
        fs::write(&file, "").unwrap();
        assert!(!cache.state(&bytes(&file)).exists);
        assert!(state(&bytes(&file)).is_file);
        assert!(cache.refresh(&bytes(&file)).is_file);
        assert!(cache.state(&bytes(&file)).is_file);

        // a listed folder has no other file, until one of them changes
        assert_eq!(list(&bytes(&folder), Some(&cache)).len(), 1);
        fs::write(&other, "").unwrap();
        assert!(!cache.state(&bytes(&other)).exists);
        cache.forget(&bytes(&other));
        assert!(cache.state(&bytes(&other)).exists);
        fs::remove_file(&other).unwrap();
        assert!(cache.state(&bytes(&other)).exists);
        cache.clear();
        assert!(!cache.state(&bytes(&other)).exists);

        let with_end = [&bytes(&file)[..], b"/"].concat();
        assert!(cache.state(&with_end).is_file && state(&with_end).is_file);
        assert!(cache.state(b"/").is_folder && state(b"/").is_folder);
        assert!(!cache.state(b"").exists && !state(b"").exists);
        assert!(!list(b"/", Some(&cache)).is_empty() && list(b"", Some(&cache)).is_empty());
        assert!(cache.state(b"Cargo.toml").exists && !cache.state(b"/none").exists);
        fs::remove_dir_all(&folder).unwrap();
    }

    #[test]
    fn links_and_folders() {
        let folder = folder("links");
        fs::create_dir_all(folder.join("a/b")).unwrap();
        fs::write(folder.join("a/b/.hidden"), "").unwrap();
        fs::write(folder.join("a/file"), "").unwrap();
        symlink("a/b", folder.join("link")).unwrap();
        symlink("none", folder.join("broken")).unwrap();
        symlink("../..", folder.join("a/b/loop")).unwrap();

        let cache = Cache::default();
        let mut found = Vec::new();
        walk(&bytes(&folder), false, Some(&cache), &mut |item| {
            let name = &item.path[bytes(&folder).len()..];
            found.push((String::from_utf8_lossy(name).into_owned(), item.is_folder));
        });
        found.sort();
        let folders = ["/a", "/a/b", "/a/b/loop", "/link", "/link/loop"];
        let files = ["/a/file", "/broken"];
        let names = |is_folder| {
            let names = found.iter().filter(move |item| item.1 == is_folder);
            names.map(|item| item.0.as_str())
        };
        assert!(names(true).eq(folders) && names(false).eq(files));

        let link = cache.state(&bytes(&folder.join("link")));
        assert!(link.is_folder && link.is_link);
        assert!(cache.state(&bytes(&folder.join("a/b/.hidden"))).is_file);
        assert!(is_hidden(b"/a/.b/") && !is_hidden(b"/.a/b"));
        fs::remove_dir_all(&folder).unwrap();
    }

    /// While a thread lists a folder, others must never miss one of its files.
    #[test]
    fn lists_are_added_at_once() {
        let folder = folder("threads");
        let files: Vec<_> = (0..300).map(|i| folder.join(i.to_string())).collect();
        for file in &files {
            fs::write(file, "").unwrap();
        }
        let cache = Cache::default();
        let done = AtomicBool::new(false);
        std::thread::scope(|scope| {
            for _ in 0..3 {
                scope.spawn(|| {
                    while !done.load(Ordering::Relaxed) {
                        assert!(files.iter().all(|file| cache.state(&bytes(file)).exists));
                    }
                });
            }
            for _ in 0..100 {
                cache.clear();
                list(&bytes(&folder), Some(&cache));
            }
            done.store(true, Ordering::Relaxed);
        });
        fs::remove_dir_all(&folder).unwrap();
    }
}
