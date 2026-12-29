//! The folders where the resources of ES are looked for, and the files that a theme can replace.
//!
//! A resource path starts with `:/`. It is looked for in the folders of the current theme, then in the
//! ones of ES itself. Both the folders and the paths that were found are kept until the theme changes.

use crate::path;
use std::collections::HashMap;
use std::sync::{Mutex, MutexGuard, PoisonError};

/// The levels of the log of ES that this module uses.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Level {
    Error,
    Debug,
}

/// What the manager asks to the rest of ES: its settings, its folders and the disk.
pub trait Host {
    fn theme_set(&self) -> Vec<u8>;
    fn user_themes_path(&self) -> Vec<u8>;
    fn themes_path(&self) -> Vec<u8>;
    fn data_path(&self) -> Vec<u8>;
    fn emulation_station_path(&self) -> Vec<u8>;
    fn exe_path(&self) -> Vec<u8>;
    fn system_data_paths(&self) -> Vec<Vec<u8>>;
    fn cwd_path(&self) -> Vec<u8>;
    fn is_directory(&self, path: &[u8]) -> bool;
    fn exists(&self, path: &[u8]) -> bool;
    fn canonical_path(&self, path: &[u8]) -> Vec<u8>;
    /// The whole file, or why it cannot be opened.
    fn read_file(&self, path: &[u8]) -> Result<Vec<u8>, Vec<u8>>;
    fn log(&self, level: Level, text: &[u8]);
}

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

fn under_resources(folder: Vec<u8>) -> Vec<u8> {
    [folder.as_slice(), b"/resources"].concat()
}

fn theme_resources(themes: Vec<u8>, theme_set: &[u8]) -> Vec<u8> {
    [themes.as_slice(), b"/", theme_set, b"/resources"].concat()
}

#[derive(Default)]
struct PathsCache {
    theme_set: Vec<u8>,
    paths: Vec<Vec<u8>>,
}

/// The folders of the resources and the paths that were already found for the current theme.
#[derive(Default)]
pub struct ResourceManager {
    paths: Mutex<PathsCache>,
    resolved: Mutex<HashMap<Vec<u8>, Vec<u8>>>,
}

impl ResourceManager {
    pub fn new() -> Self {
        Self::default()
    }

    /// The folders where the resources are looked for, in order. They are made again when `ThemeSet`
    /// changes, and the paths that were already found are forgotten.
    pub fn resource_paths(&self, host: &impl Host) -> Vec<Vec<u8>> {
        let theme_set = host.theme_set();
        let mut cache = lock(&self.paths);
        if cache.paths.is_empty() || cache.theme_set != theme_set {
            cache.theme_set = theme_set.clone();
            let mut paths = Vec::new();

            // the theme of the user can replace the resources of ES, then the installed themes can
            let user_themes = host.user_themes_path();
            if !user_themes.is_empty() {
                let theme_path = theme_resources(user_themes, &theme_set);
                if host.is_directory(&theme_path) {
                    paths.push(theme_path);
                }
            }
            let themes = host.themes_path();
            if !themes.is_empty() {
                let theme_path = theme_resources(themes, &theme_set);
                if host.is_directory(&theme_path) {
                    paths.push(theme_path);
                }
            }

            // user data, then the folder of ES and the one of the executable
            paths.push(under_resources(host.data_path()));
            let es_path = host.emulation_station_path();
            paths.push(under_resources(es_path.clone()));
            let exe_path = host.exe_path();
            if es_path != exe_path {
                paths.push(under_resources(exe_path));
            }

            // installed resources, then the working folder
            for folder in host.system_data_paths() {
                paths.push(under_resources(folder));
            }
            let cwd = under_resources(host.cwd_path());
            if !paths.contains(&cwd) {
                paths.push(cwd);
            }

            cache.paths = paths;
            lock(&self.resolved).clear();
        }
        cache.paths.clone()
    }

    /// The file of a `:/` path, or the path unchanged if it is not a resource or is not found.
    pub fn resource_path(&self, path: &[u8], host: &impl Host) -> Vec<u8> {
        if path.len() < 2 || path[0] != b':' || path[1] != b'/' {
            return path.to_vec();
        }

        let found = lock(&self.resolved).get(path).cloned();
        if let Some(found) = found {
            return found;
        }

        // The name after `:/` stops at a zero byte, as the C++ code built its path from `&path[2]`.
        let rest = &path[2..];
        let end = rest
            .iter()
            .position(|byte| *byte == 0)
            .unwrap_or(rest.len());
        for folder in self.resource_paths(host) {
            let mut test = Vec::with_capacity(folder.len() + 1 + end);
            test.extend_from_slice(&folder);
            test.push(b'/');
            test.extend_from_slice(&rest[..end]);
            if host.exists(&test) {
                lock(&self.resolved).insert(path.to_vec(), test.clone());
                return test;
            }
        }

        let mut message = b"Resource path not found: ".to_vec();
        message.extend_from_slice(path);
        host.log(Level::Debug, &message);
        lock(&self.resolved).insert(path.to_vec(), path.to_vec());

        path.to_vec()
    }

    /// The content of a resource or of a file, or None if it is not there or cannot be opened.
    pub fn file_data(&self, path: &[u8], host: &impl Host) -> Option<Vec<u8>> {
        let resolved = self.resource_path(path, host);
        if !host.exists(&resolved) {
            return None;
        }
        match host.read_file(&resolved) {
            Ok(data) => Some(data),
            Err(error) => {
                let mut message = b"Failed to open file: '".to_vec();
                message.extend_from_slice(&resolved);
                message.extend_from_slice(b"': ");
                message.extend_from_slice(&error);
                host.log(Level::Error, &message);
                None
            }
        }
    }

    /// Whether a file or a resource exists. An animated image can have the index of its frame after a
    /// comma: `image.gif,2` is `image.gif`.
    pub fn file_exists(&self, path: &[u8], host: &impl Host) -> bool {
        let mut path = path;
        while path::extension(path, true).contains(&b',') {
            let Some(index) = path.iter().rposition(|byte| *byte == b',') else {
                break;
            };
            path = &path[..index];
        }

        let first = path.first().copied().unwrap_or(0);
        if first != b':' && first != b'~' && first != b'/' {
            return host.exists(path);
        }

        if self.resource_path(path, host).as_slice() != path {
            return true;
        }

        host.exists(&host.canonical_path(path))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};
    use std::collections::BTreeMap;
    use std::sync::Arc;

    type Contents = Result<Vec<u8>, Vec<u8>>;

    #[derive(Default)]
    struct Fake {
        theme_set: RefCell<Vec<u8>>,
        user_themes: RefCell<Vec<u8>>,
        themes: RefCell<Vec<u8>>,
        data: RefCell<Vec<u8>>,
        emulation_station: RefCell<Vec<u8>>,
        exe: RefCell<Vec<u8>>,
        system_data: RefCell<Vec<Vec<u8>>>,
        cwd: RefCell<Vec<u8>>,
        folders: RefCell<Vec<Vec<u8>>>,
        files: RefCell<BTreeMap<Vec<u8>, Contents>>,
        logs: RefCell<Vec<(Level, Vec<u8>)>>,
        directory_calls: Cell<usize>,
        exists_calls: Cell<usize>,
    }

    impl Fake {
        fn folder(&self, path: &[u8]) {
            self.folders.borrow_mut().push(path.to_vec());
        }

        fn file(&self, path: &[u8], content: &[u8]) {
            self.files
                .borrow_mut()
                .insert(path.to_vec(), Ok(content.to_vec()));
        }

        fn unreadable(&self, path: &[u8], error: &[u8]) {
            self.files
                .borrow_mut()
                .insert(path.to_vec(), Err(error.to_vec()));
        }

        fn logs(&self) -> Vec<(Level, Vec<u8>)> {
            std::mem::take(&mut *self.logs.borrow_mut())
        }
    }

    impl Host for Fake {
        fn theme_set(&self) -> Vec<u8> {
            self.theme_set.borrow().clone()
        }

        fn user_themes_path(&self) -> Vec<u8> {
            self.user_themes.borrow().clone()
        }

        fn themes_path(&self) -> Vec<u8> {
            self.themes.borrow().clone()
        }

        fn data_path(&self) -> Vec<u8> {
            self.data.borrow().clone()
        }

        fn emulation_station_path(&self) -> Vec<u8> {
            self.emulation_station.borrow().clone()
        }

        fn exe_path(&self) -> Vec<u8> {
            self.exe.borrow().clone()
        }

        fn system_data_paths(&self) -> Vec<Vec<u8>> {
            self.system_data.borrow().clone()
        }

        fn cwd_path(&self) -> Vec<u8> {
            self.cwd.borrow().clone()
        }

        fn is_directory(&self, path: &[u8]) -> bool {
            self.directory_calls.set(self.directory_calls.get() + 1);
            self.folders.borrow().iter().any(|folder| folder == path)
        }

        fn exists(&self, path: &[u8]) -> bool {
            self.exists_calls.set(self.exists_calls.get() + 1);
            self.folders.borrow().iter().any(|folder| folder == path)
                || self.files.borrow().contains_key(path)
        }

        fn canonical_path(&self, path: &[u8]) -> Vec<u8> {
            if path.starts_with(b":/") {
                return path.to_vec();
            }
            let clean = path::generic(path);
            if clean.starts_with(b"/") {
                return clean.into_owned();
            }
            if self.exists(&clean) {
                return path::normalize(&[self.cwd.borrow().as_slice(), b"/", &clean].concat())
                    .into_owned();
            }
            clean.into_owned()
        }

        fn read_file(&self, path: &[u8]) -> Result<Vec<u8>, Vec<u8>> {
            match self.files.borrow().get(path) {
                Some(Ok(content)) => Ok(content.clone()),
                Some(Err(error)) => Err(error.clone()),
                None => Err(b"No such file or directory".to_vec()),
            }
        }

        fn log(&self, level: Level, text: &[u8]) {
            self.logs.borrow_mut().push((level, text.to_vec()));
        }
    }

    fn basic_host() -> Fake {
        let host = Fake::default();
        *host.theme_set.borrow_mut() = b"dark".to_vec();
        *host.user_themes.borrow_mut() = b"/home/me/themes".to_vec();
        *host.themes.borrow_mut() = b"/usr/share/themes".to_vec();
        *host.data.borrow_mut() = b"/home/me/data".to_vec();
        *host.emulation_station.borrow_mut() = b"/app".to_vec();
        *host.exe.borrow_mut() = b"/app/bin".to_vec();
        *host.system_data.borrow_mut() = vec![b"/usr/share".to_vec(), b"/usr/local".to_vec()];
        *host.cwd.borrow_mut() = b"/work".to_vec();
        host
    }

    fn paths(host: &Fake) -> Vec<Vec<u8>> {
        ResourceManager::new().resource_paths(host)
    }

    #[test]
    fn folders_follow_the_order_and_ignore_missing_theme_folders() {
        let host = basic_host();
        host.folder(b"/home/me/themes/dark/resources");

        let manager = ResourceManager::new();
        assert_eq!(
            manager.resource_paths(&host),
            [
                &b"/home/me/themes/dark/resources"[..],
                b"/home/me/data/resources",
                b"/app/resources",
                b"/app/bin/resources",
                b"/usr/share/resources",
                b"/usr/local/resources",
                b"/work/resources",
            ]
        );
        let calls = host.directory_calls.get();
        // the same theme keeps the folders and does not look at the disk again
        assert_eq!(manager.resource_paths(&host), manager.resource_paths(&host));
        assert_eq!(host.directory_calls.get(), calls);

        // other folders without another theme are not used
        *host.user_themes.borrow_mut() = b"/other/themes".to_vec();
        *host.cwd.borrow_mut() = b"/elsewhere".to_vec();
        assert!(manager
            .resource_paths(&host)
            .contains(&b"/home/me/data/resources".to_vec()));
        assert!(!manager
            .resource_paths(&host)
            .contains(&b"/elsewhere/resources".to_vec()));

        // another theme makes the folders again and forgets the paths it found
        host.folder(b"/other/themes/light/resources");
        *host.theme_set.borrow_mut() = b"light".to_vec();
        assert_eq!(
            manager.resource_paths(&host),
            [
                &b"/other/themes/light/resources"[..],
                b"/home/me/data/resources",
                b"/app/resources",
                b"/app/bin/resources",
                b"/usr/share/resources",
                b"/usr/local/resources",
                b"/elsewhere/resources",
            ]
        );
    }

    #[test]
    fn folders_skip_empty_theme_paths_and_duplicate_cwd() {
        let host = basic_host();
        *host.user_themes.borrow_mut() = Vec::new();
        *host.themes.borrow_mut() = Vec::new();
        *host.emulation_station.borrow_mut() = b"/app".to_vec();
        *host.exe.borrow_mut() = b"/app".to_vec();
        *host.system_data.borrow_mut() =
            vec![b"/usr/share".to_vec(), Vec::new(), b"/usr/share".to_vec()];
        *host.cwd.borrow_mut() = b"/home/me/data".to_vec();

        assert_eq!(
            paths(&host),
            [
                &b"/home/me/data/resources"[..],
                b"/app/resources",
                b"/usr/share/resources",
                b"/resources",
                b"/usr/share/resources",
            ]
        );
    }

    #[test]
    fn resource_paths_resolve_and_stay_in_the_cache_until_the_theme_changes() {
        let host = basic_host();
        host.folder(b"/home/me/data/resources");
        host.file(b"/home/me/data/resources/icon.png", b"icon");
        let manager = ResourceManager::new();

        assert_eq!(
            manager.resource_path(b":/icon.png", &host),
            b"/home/me/data/resources/icon.png"
        );
        // A path that is not a resource is left alone, even if its name is a resource one
        for path in [
            &b"icon.png"[..],
            b"/abs/icon.png",
            b"~/icon.png",
            b":",
            b":x",
            b"",
        ] {
            assert_eq!(manager.resource_path(path, &host), path);
        }
        assert_eq!(manager.resource_path(b":/missing", &host), b":/missing");
        assert_eq!(
            host.logs(),
            [(Level::Debug, b"Resource path not found: :/missing".to_vec())]
        );

        // The missing path was kept: a new file does not change it before the theme changes
        host.file(b"/home/me/data/resources/missing", b"new");
        assert_eq!(manager.resource_path(b":/missing", &host), b":/missing");
        assert!(host.logs().is_empty());
        assert_eq!(
            manager.resource_path(b":/icon.png", &host),
            b"/home/me/data/resources/icon.png"
        );

        // Another theme clears both caches when the folders are asked again. A path that was
        // already found is still given before that, as the old `getResourcePath` did.
        host.folder(b"/home/me/themes/light/resources");
        host.file(b"/home/me/themes/light/resources/icon.png", b"light");
        *host.theme_set.borrow_mut() = b"light".to_vec();
        assert_eq!(
            manager.resource_path(b":/icon.png", &host),
            b"/home/me/data/resources/icon.png"
        );
        assert_eq!(
            manager.resource_paths(&host)[0],
            b"/home/me/themes/light/resources"
        );
        assert_eq!(
            manager.resource_path(b":/icon.png", &host),
            b"/home/me/themes/light/resources/icon.png"
        );
        assert_eq!(
            manager.resource_path(b":/missing", &host),
            b"/home/me/data/resources/missing"
        );
    }

    #[test]
    fn resources_look_in_every_folder_in_order() {
        let host = basic_host();
        host.folder(b"/usr/share/resources");
        host.folder(b"/work/resources");
        *host.cwd.borrow_mut() = b"/work".to_vec();
        host.file(b"/usr/share/resources/a", b"usr");
        host.file(b"/work/resources/a", b"work");
        let manager = ResourceManager::new();
        assert_eq!(
            manager.resource_path(b":/a", &host),
            b"/usr/share/resources/a"
        );

        host.file(b"/app/bin/resources/b", b"exe");
        assert_eq!(
            manager.resource_path(b":/b", &host),
            b"/app/bin/resources/b"
        );

        // A directory counts as an existing path, as Utils::FileSystem::exists does
        host.folder(b"/work/resources/dir");
        assert_eq!(
            manager.resource_path(b":/dir", &host),
            b"/work/resources/dir"
        );
    }

    #[test]
    fn file_data_reads_files_and_logs_what_cannot_be_opened() {
        let host = basic_host();
        host.folder(b"/home/me/data/resources");
        host.file(b"/home/me/data/resources/data.bin", b"a\0b\xff");
        host.file(b"/home/me/data/resources/empty", b"");
        host.unreadable(b"/home/me/data/resources/denied", b"Permission denied");
        host.file(b"/abs/file", b"absolute");
        let manager = ResourceManager::new();

        assert_eq!(
            manager.file_data(b":/data.bin", &host),
            Some(b"a\0b\xff".to_vec())
        );
        assert_eq!(manager.file_data(b":/empty", &host), Some(Vec::new()));
        assert_eq!(
            manager.file_data(b"/abs/file", &host),
            Some(b"absolute".to_vec())
        );
        assert_eq!(manager.file_data(b"missing", &host), None);
        assert!(host.logs().is_empty());

        assert_eq!(manager.file_data(b":/denied", &host), None);
        assert_eq!(
            host.logs(),
            [(
                Level::Error,
                b"Failed to open file: '/home/me/data/resources/denied': Permission denied"
                    .to_vec()
            )]
        );
        assert_eq!(manager.file_data(b":/absent", &host), None);
        assert_eq!(
            host.logs(),
            [(Level::Debug, b"Resource path not found: :/absent".to_vec())]
        );
    }

    #[test]
    fn file_exists_follows_the_prefix_and_the_animated_image_index() {
        let host = basic_host();
        host.folder(b"/home/me/data/resources");
        host.file(b"/home/me/data/resources/anim.gif", b"gif");
        host.file(b"/home/me/data/resources/a,b.png", b"comma");
        host.file(b"/abs/pic.png", b"abs");
        host.file(b"relative/file", b"rel");
        host.file(b"relative/file.gif", b"gif");
        host.folder(b"/abs/");
        host.file(b"/abs/plain", b"plain");
        let manager = ResourceManager::new();

        for (path, expected) in [
            (&b":/anim.gif"[..], true),
            (b":/anim.gif,0", true),
            (b":/anim.gif,12", true),
            (b":/anim.gif,12,3", true),
            (b":/anim.gif,", true),
            (b":/absent.gif,0", false),
            (b":/a,b.png", true),
            (b":/a,b.gif", false),
            (b":/absent,1", false),
            (b"/abs/pic.png", true),
            (b"/abs/pic.png,0", true),
            (b"/abs/pic.png,1,2", true),
            (b"/abs//pic.png", true),
            (b"/abs/missing", false),
            (b"relative/file", true),
            (b"relative/file,0", false),
            (b"relative/file.gif,0", true),
            (b"relative/missing", false),
            (b"~/missing", false),
            (b"", false),
        ] {
            assert_eq!(manager.file_exists(path, &host), expected, "{path:?}");
        }

        // A file at the root of the resources exists when a resource folder is there
        host.folder(b"/work/resources");
        host.folder(b"/work/resources/");
        *host.cwd.borrow_mut() = b"/work".to_vec();
        assert_eq!(manager.resource_path(b":/", &host), b"/work/resources/");
        assert!(manager.file_exists(b":/", &host));

        // `:/` paths only use the folders of the resources, not the plain disk
        host.file(b":/literal", b"odd");
        *host.theme_set.borrow_mut() = b"other".to_vec();
        assert!(manager.file_exists(b":/literal", &host));
    }

    #[test]
    fn file_exists_of_an_absolute_path_uses_the_canonical_path() {
        let host = basic_host();
        host.file(b"/abs/pic.png", b"abs");
        let manager = ResourceManager::new();
        assert!(manager.file_exists(b"/abs//pic.png", &host));
        assert!(!manager.file_exists(b"/abs//missing", &host));
        assert!(manager.file_exists(b"/abs/pic.png,0", &host));
    }

    #[test]
    fn canonical_paths_are_asked_only_after_the_resource_lookup() {
        let host = basic_host();
        host.folder(b"/home/me/data/resources");
        host.file(b"/home/me/data/resources/a", b"a");
        let manager = ResourceManager::new();
        assert!(manager.file_exists(b":/a", &host));
        assert!(!manager.file_exists(b":/absent", &host));
        assert!(host
            .logs()
            .iter()
            .any(|(_, text)| text == b"Resource path not found: :/absent"));
    }

    struct SharedHost {
        files: Vec<(Vec<u8>, Vec<u8>)>,
        theme: Mutex<Vec<u8>>,
    }

    impl SharedHost {
        fn set_theme(&self, theme: &[u8]) {
            *self.theme.lock().unwrap() = theme.to_vec();
        }
    }

    impl Host for SharedHost {
        fn theme_set(&self) -> Vec<u8> {
            self.theme.lock().unwrap().clone()
        }

        fn user_themes_path(&self) -> Vec<u8> {
            b"/themes".to_vec()
        }

        fn themes_path(&self) -> Vec<u8> {
            Vec::new()
        }

        fn data_path(&self) -> Vec<u8> {
            b"/data".to_vec()
        }

        fn emulation_station_path(&self) -> Vec<u8> {
            b"/app".to_vec()
        }

        fn exe_path(&self) -> Vec<u8> {
            b"/app".to_vec()
        }

        fn system_data_paths(&self) -> Vec<Vec<u8>> {
            Vec::new()
        }

        fn cwd_path(&self) -> Vec<u8> {
            b"/work".to_vec()
        }

        fn is_directory(&self, path: &[u8]) -> bool {
            path == b"/themes/a/resources" || path == b"/themes/b/resources"
        }

        fn exists(&self, path: &[u8]) -> bool {
            self.files.iter().any(|(file, _)| file.as_slice() == path)
        }

        fn canonical_path(&self, path: &[u8]) -> Vec<u8> {
            path.to_vec()
        }

        fn read_file(&self, path: &[u8]) -> Result<Vec<u8>, Vec<u8>> {
            self.files
                .iter()
                .find(|(file, _)| file.as_slice() == path)
                .map(|(_, content)| content.clone())
                .ok_or_else(|| b"missing".to_vec())
        }

        fn log(&self, _level: Level, _text: &[u8]) {}
    }

    #[test]
    fn threads_share_the_manager() {
        let host = Arc::new(SharedHost {
            files: vec![
                (b"/themes/a/resources/icon".to_vec(), b"a".to_vec()),
                (b"/themes/b/resources/icon".to_vec(), b"b".to_vec()),
            ],
            theme: Mutex::new(b"a".to_vec()),
        });
        let manager = Arc::new(ResourceManager::new());
        std::thread::scope(|scope| {
            for worker in 0..4 {
                let host = Arc::clone(&host);
                let manager = Arc::clone(&manager);
                scope.spawn(move || {
                    for step in 0..500 {
                        if worker == 0 && step % 50 == 0 {
                            host.set_theme(if step % 100 == 0 { b"a" } else { b"b" });
                        }
                        let paths = manager.resource_paths(&*host);
                        assert_eq!(paths.len(), 4);
                        let resolved = manager.resource_path(b":/icon", &*host);
                        assert!(
                            resolved == b"/themes/a/resources/icon"
                                || resolved == b"/themes/b/resources/icon"
                                || resolved == b":/icon"
                        );
                        assert!(manager.file_exists(b"/themes/a/resources/icon", &*host));
                    }
                });
            }
        });
    }
}
