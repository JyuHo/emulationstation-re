//! The state of the library of a `RomM` server that ES keeps in memory: the systems of `es_systems`, the
//! snapshot of a server and the games that ES shows, downloaded or not.

use crate::case;
use crate::os::OsStrExt;
use crate::path;
use crate::romm_catalog::{Part, Record};
use crate::romm_collections;
use crate::romm_medias::COUNT;
use std::collections::{BTreeMap, BTreeSet, HashMap};
use std::ffi::OsStr;
use std::fs;
use std::path::Path;
use std::sync::{Mutex, MutexGuard, PoisonError};

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct RemoteGame {
    pub rom_id: i32,
    pub file_id: i32,
    pub size: i64,
    pub file_name: Vec<u8>,
    pub media_url: [Vec<u8>; COUNT],
    pub media_file: [Vec<u8>; COUNT],
    pub kind: Vec<u8>,
    pub folder_name: Vec<u8>,
    pub parts: Vec<Part>,
    pub discs: Vec<Vec<u8>>,
}

impl RemoteGame {
    pub fn from_record(record: &Record) -> Self {
        RemoteGame {
            rom_id: record.rom_id,
            file_id: record.file_id,
            size: record.size,
            file_name: record.file_name.clone(),
            media_url: record.media_url.clone(),
            media_file: record.media_file.clone(),
            kind: record.kind.clone(),
            folder_name: record.folder_name.clone(),
            parts: record.parts.clone(),
            discs: record.discs.clone(),
        }
    }

    /// True when it is a multi-file game, in one of the kinds of `CatalogRecord`.
    pub fn kind_is(&self, kind: &[u8]) -> bool {
        self.kind == kind
    }

    /// Every size of its files
    pub fn parts_size(&self) -> i64 {
        self.parts.iter().map(|part| part.size).sum()
    }

    /// Whether it has a part of the given kind (`.m3u` in an `m3u` game) and gives its path.
    pub fn playlist_part(&self) -> Option<&[u8]> {
        if self.kind != b"m3u" {
            return None;
        }
        self.parts
            .iter()
            .map(|part| &part.path[..])
            .find(|path| crate::romm::lower_extension(path) == b".m3u")
    }
}

#[derive(Default)]
struct Catalog {
    active: bool,
    base_url: Vec<u8>,
    media_dir: [Vec<u8>; COUNT],
    systems_with_games: BTreeSet<Vec<u8>>,
    cached_media: [BTreeSet<Vec<u8>>; COUNT],
    image_media: i32,
    system_paths: BTreeMap<Vec<u8>, Vec<u8>>,
    system_extensions: BTreeMap<Vec<u8>, BTreeSet<Vec<u8>>>,
    favorite_keys: BTreeSet<Vec<u8>>,
    remote_games: HashMap<Vec<u8>, RemoteGame>,
    rom_ids: HashMap<Vec<u8>, i32>,
    known_games: HashMap<Vec<u8>, RemoteGame>,
    defined_systems: BTreeSet<Vec<u8>>,
    system_full_names: BTreeMap<Vec<u8>, Vec<u8>>,
}

static CATALOG: Mutex<Option<Catalog>> = Mutex::new(None);

#[cfg(test)]
static TEST_LOCK: Mutex<()> = Mutex::new(());

#[cfg(test)]
pub(crate) fn test_lock() -> MutexGuard<'static, ()> {
    TEST_LOCK.lock().unwrap_or_else(PoisonError::into_inner)
}

fn lock() -> MutexGuard<'static, Option<Catalog>> {
    CATALOG.lock().unwrap_or_else(PoisonError::into_inner)
}

fn state() -> MutexGuard<'static, Option<Catalog>> {
    let mut guard = lock();
    if guard.is_none() {
        *guard = Some(Catalog {
            image_media: -1,
            ..Catalog::default()
        });
    }
    guard
}

fn with<R>(work: impl FnOnce(&Catalog) -> R) -> R {
    work(state().as_ref().expect("the catalog was just created"))
}

fn with_mut<R>(work: impl FnOnce(&mut Catalog) -> R) -> R {
    work(state().as_mut().expect("the catalog was just created"))
}

/// Starts a new index, before the systems of `es_systems` are added.
pub fn begin() {
    *state() = Some(Catalog {
        image_media: -1,
        ..Catalog::default()
    });
}

fn split_extensions(text: &[u8]) -> Vec<Vec<u8>> {
    let is_separator = |byte: &u8| matches!(byte, b' ' | b'\t' | b'\r' | b'\n' | b',');
    let mut extensions = Vec::new();
    let mut start = None;
    for (index, byte) in text.iter().enumerate() {
        if is_separator(byte) {
            if let Some(from) = start.take() {
                extensions.push(case::lower(&text[from..index]));
            }
        } else if start.is_none() {
            start = Some(index);
        }
    }
    if let Some(from) = start {
        extensions.push(case::lower(&text[from..]));
    }
    extensions
}

/// Adds a system of `es_systems` to the index. The path is already normalized like `SystemData` does.
pub fn add_system(name: &[u8], full_name: &[u8], system_path: &[u8], extensions: &[u8]) {
    if name.is_empty() {
        return;
    }
    with_mut(|catalog| {
        catalog.defined_systems.insert(name.to_vec());
        catalog.system_full_names.insert(
            name.to_vec(),
            if full_name.is_empty() {
                name.to_vec()
            } else {
                full_name.to_vec()
            },
        );
        if !system_path.is_empty() {
            catalog
                .system_paths
                .insert(name.to_vec(), path::generic(system_path).into_owned());
        }
        let set = catalog.system_extensions.entry(name.to_vec()).or_default();
        for extension in split_extensions(extensions) {
            set.insert(extension);
        }
    });
}

fn directory_names(directory: &[u8]) -> Vec<Vec<u8>> {
    let read = match fs::read_dir(Path::new(OsStr::from_bytes(directory))) {
        Ok(read) => read,
        Err(_) => return Vec::new(),
    };
    let mut names = Vec::new();
    for entry in read.flatten() {
        let name = entry.file_name();
        let name = name.as_bytes();
        let path = [directory, b"/", name].concat();
        if !crate::disk::is_hidden(&path) {
            names.push(name.to_vec());
        }
    }
    names
}

fn is_directory(directory: &[u8]) -> bool {
    Path::new(OsStr::from_bytes(directory)).is_dir()
}

/// What `prepare_library` reads. `image` is the media shown or -1.
pub struct Library<'a> {
    pub usable: bool,
    pub base_url: &'a [u8],
    pub library_dir: &'a [u8],
    pub collections_snapshot: &'a [u8],
    pub media_dirs: &'a [&'a [u8]],
    pub hidden_systems: &'a [&'a [u8]],
    pub image: i32,
    pub sync_favorites: bool,
}

/// Reads the library directory and the cache of the medias, and prepares the favorites. Returns whether
/// the library folder is there; `is_active()` tells whether it has games.
pub fn prepare_library(library: &Library) -> bool {
    with_mut(|catalog| {
        catalog.active = false;
        catalog.base_url.clear();
        catalog.systems_with_games.clear();
        for index in 0..COUNT {
            catalog.media_dir[index].clear();
            catalog.cached_media[index].clear();
        }
        catalog.favorite_keys.clear();

        if !library.usable {
            return false;
        }

        catalog.base_url = library.base_url.to_vec();
        if !is_directory(library.library_dir) {
            return false;
        }

        for name in directory_names(library.library_dir) {
            let extension = path::extension(&name, true);
            if case::lower(extension) != b".xml" {
                continue;
            }
            let system = path::stem(&name).to_vec();
            if !library.hidden_systems.contains(&system.as_slice()) {
                catalog.systems_with_games.insert(system);
            }
        }

        catalog.image_media = library.image;
        for index in 0..COUNT {
            let directory = library.media_dirs.get(index).copied().unwrap_or_default();
            catalog.media_dir[index] = directory.to_vec();
            if !is_directory(directory) {
                continue;
            }
            for name in directory_names(directory) {
                catalog.cached_media[index].insert(name);
            }
        }

        if library.sync_favorites {
            if let Some(collections) = romm_collections::read_snapshot_file(Path::new(
                OsStr::from_bytes(library.collections_snapshot),
            )) {
                for collection in collections {
                    if !collection.favorite {
                        continue;
                    }
                    for (system, file) in collection.games {
                        let mut key = system;
                        key.push(b'/');
                        key.extend_from_slice(&file);
                        catalog.favorite_keys.insert(key);
                    }
                }
            }
        }

        catalog.active = !catalog.systems_with_games.is_empty();
        true
    })
}

pub fn is_active() -> bool {
    with(|catalog| catalog.active)
}

pub fn base_url() -> Vec<u8> {
    with(|catalog| catalog.base_url.clone())
}

pub fn has_games_for(system: &[u8]) -> bool {
    with(|catalog| catalog.active && catalog.systems_with_games.contains(system))
}

pub fn systems_with_games() -> Vec<Vec<u8>> {
    with(|catalog| catalog.systems_with_games.iter().cloned().collect())
}

pub fn defined_systems() -> Vec<Vec<u8>> {
    with(|catalog| catalog.defined_systems.iter().cloned().collect())
}

pub fn system_full_name(system: &[u8]) -> Vec<u8> {
    with(|catalog| {
        catalog
            .system_full_names
            .get(system)
            .cloned()
            .unwrap_or_else(|| system.to_vec())
    })
}

pub fn system_path(system: &[u8]) -> Vec<u8> {
    with(|catalog| {
        catalog
            .system_paths
            .get(system)
            .cloned()
            .unwrap_or_default()
    })
}

pub fn system_extensions(system: &[u8]) -> Vec<Vec<u8>> {
    with(|catalog| {
        catalog
            .system_extensions
            .get(system)
            .map(|extensions| extensions.iter().cloned().collect())
            .unwrap_or_default()
    })
}

pub fn image_media() -> i32 {
    with(|catalog| catalog.image_media)
}

pub fn media_dir(media: usize) -> Vec<u8> {
    with(|catalog| catalog.media_dir.get(media).cloned().unwrap_or_default())
}

pub fn cached_count(media: usize) -> usize {
    with(|catalog| catalog.cached_media.get(media).map_or(0, BTreeSet::len))
}

pub fn is_cached(media: usize, file: &[u8]) -> bool {
    with(|catalog| {
        catalog
            .cached_media
            .get(media)
            .is_some_and(|files| files.contains(file))
    })
}

pub fn is_favorite(system: &[u8], file: &[u8]) -> bool {
    with(|catalog| {
        if catalog.favorite_keys.is_empty() {
            return false;
        }
        let mut key = system.to_vec();
        key.push(b'/');
        key.extend_from_slice(file);
        catalog.favorite_keys.contains(&key)
    })
}

pub fn favorite_keys() -> Vec<Vec<u8>> {
    with(|catalog| catalog.favorite_keys.iter().cloned().collect())
}

pub fn get_remote_game(game_path: &[u8]) -> Option<RemoteGame> {
    with(|catalog| catalog.remote_games.get(game_path).cloned())
}

pub fn get_known_game(game_path: &[u8]) -> Option<RemoteGame> {
    with(|catalog| catalog.known_games.get(game_path).cloned())
}

pub fn register_remote(game_path: &[u8], game: RemoteGame) {
    with_mut(|catalog| {
        catalog.remote_games.insert(game_path.to_vec(), game);
    });
}

pub fn set_known(game_path: &[u8], game: RemoteGame, rom_id: i32) {
    with_mut(|catalog| {
        if rom_id > 0 {
            catalog.rom_ids.insert(game_path.to_vec(), rom_id);
        }
        catalog.known_games.insert(game_path.to_vec(), game);
    });
}

pub fn get_rom_id(game_path: &[u8]) -> i32 {
    with(|catalog| catalog.rom_ids.get(game_path).copied().unwrap_or(0))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::romm_medias::Media;

    fn test_folder(name: &str) -> std::path::PathBuf {
        let folder =
            std::env::temp_dir().join(format!("es-catalog-state-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        fs::create_dir_all(&folder).unwrap();
        folder
    }

    #[test]
    fn systems_and_extensions() {
        let _guard = test_lock();
        begin();
        add_system(
            b"psx",
            b"PlayStation",
            b"/roms/psx//",
            b".cue .CUE\t.m3u\r\n,chd",
        );
        add_system(b"", b"ignored", b"/roms", b"");
        assert_eq!(defined_systems(), [b"psx".to_vec()]);
        assert_eq!(system_full_name(b"psx"), b"PlayStation");
        assert_eq!(system_full_name(b"nes"), b"nes");
        assert_eq!(system_path(b"psx"), b"/roms/psx");
        assert_eq!(system_path(b"nes"), b"");
        assert_eq!(
            system_extensions(b"psx"),
            [b".cue".to_vec(), b".m3u".to_vec(), b"chd".to_vec()]
        );
        assert!(!has_games_for(b"psx"));
    }

    #[test]
    fn prepares_the_library_and_medias() {
        let _guard = test_lock();
        let root = test_folder("library");
        let library = root.join("library");
        let covers = root.join("covers");
        fs::create_dir_all(&library).unwrap();
        fs::create_dir_all(&covers).unwrap();
        fs::write(library.join("snes.xml"), b"<rommLibrary/>").unwrap();
        fs::write(library.join("nes.XML"), b"<rommLibrary/>").unwrap();
        fs::write(library.join("readme.txt"), b"").unwrap();
        fs::write(library.join("hide.xml"), b"").unwrap();
        fs::write(library.join(".hidden.xml"), b"").unwrap();
        fs::write(covers.join("1.png"), b"").unwrap();
        fs::write(covers.join(".hidden.png"), b"").unwrap();
        let snapshot = root.join("collections.xml");
        fs::write(
            &snapshot,
            br#"<rommCollections version="1"><collection key="c1" smart="false" favorite="true" name="F"><game system="snes" file="a.sfc"/></collection><collection key="c2" smart="false" name="G"><game system="nes" file="b.nes"/></collection></rommCollections>"#,
        )
        .unwrap();

        let base = root.to_string_lossy().into_owned().into_bytes();
        let mut dirs = vec![Vec::new(); COUNT];
        dirs[Media::Cover as usize] = covers.to_string_lossy().into_owned().into_bytes();
        let dir_views: Vec<&[u8]> = dirs.iter().map(Vec::as_slice).collect();
        let hidden = vec![&b"hide"[..]];
        begin();
        add_system(b"snes", b"Super NES", b"/roms/snes", b".sfc");
        let library_dir = library.to_string_lossy().into_owned();
        let snapshot_path = snapshot.to_string_lossy().into_owned();
        let library_input = |usable, image, sync_favorites| Library {
            usable,
            base_url: &base,
            library_dir: library_dir.as_bytes(),
            collections_snapshot: snapshot_path.as_bytes(),
            media_dirs: &dir_views,
            hidden_systems: &hidden,
            image,
            sync_favorites,
        };
        assert!(!prepare_library(&library_input(
            false,
            Media::Cover as i32,
            true
        )));
        assert!(!is_active());

        assert!(prepare_library(&library_input(
            true,
            Media::Cover as i32,
            true
        )));
        assert!(is_active() && has_games_for(b"snes") && has_games_for(b"nes"));
        assert!(!has_games_for(b"hide"));
        assert!(!has_games_for(b".hidden"));
        assert!(is_cached(Media::Cover as usize, b"1.png"));
        assert!(!is_cached(Media::Cover as usize, b".hidden.png"));
        assert!(!is_cached(Media::Cover as usize, b"2.png"));
        assert!(is_favorite(b"snes", b"a.sfc"));
        assert!(!is_favorite(b"nes", b"b.nes"));
        assert_eq!(image_media(), Media::Cover as i32);
        assert_eq!(
            media_dir(Media::Cover as usize),
            covers.to_string_lossy().into_owned().into_bytes()
        );

        // Without favorites synced, only the library is indexed
        assert!(prepare_library(&library_input(true, -1, false)));
        assert!(favorite_keys().is_empty());
        assert_eq!(image_media(), -1);
        fs::remove_dir_all(&root).unwrap();
    }

    #[test]
    fn games_by_path() {
        let _guard = test_lock();
        begin();
        let mut remote = RemoteGame {
            rom_id: 7,
            file_id: 9,
            size: 42,
            file_name: b"Game.sfc".to_vec(),
            ..RemoteGame::default()
        };
        remote.media_url[0] = b"/a.png".to_vec();
        let path = b"/roms/snes/Game.sfc";
        assert!(get_remote_game(path).is_none());
        register_remote(path, remote.clone());
        assert_eq!(get_remote_game(path), Some(remote.clone()));
        assert!(get_known_game(path).is_none());
        set_known(path, remote, 7);
        assert_eq!(get_rom_id(path), 7);
        assert!(get_known_game(path).is_some());
        assert_eq!(get_rom_id(b"/other"), 0);
    }

    #[test]
    fn multi_file_games() {
        let _guard = test_lock();
        let mut game = RemoteGame {
            kind: b"m3u".to_vec(),
            parts: vec![
                Part {
                    id: 1,
                    path: b"Game (Disc 1).cue".to_vec(),
                    size: 10,
                    rom_id: 0,
                },
                Part {
                    id: 2,
                    path: b"Game.m3u".to_vec(),
                    size: 5,
                    rom_id: 0,
                },
            ],
            ..RemoteGame::default()
        };
        assert_eq!(game.parts_size(), 15);
        assert_eq!(game.playlist_part(), Some(&b"Game.m3u"[..]));
        game.kind = b"loose".to_vec();
        assert_eq!(game.playlist_part(), None);
    }
}
