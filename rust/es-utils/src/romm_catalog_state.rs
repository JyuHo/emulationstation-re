//! The state of the library of a `RomM` server that ES keeps in memory: the systems of `es_systems`, the
//! snapshot of a server and the games that ES shows, downloaded or not.

use crate::case;
use crate::disk::to_path;
use crate::os::OsStrExt;
use crate::path;
use crate::romm_account::Config;
use crate::romm_catalog::{Part, Record};
use crate::romm_collections;
use crate::romm_config::image_media;
use crate::romm_demand;
use crate::romm_medias::{Media, COUNT, MEDIAS};
use crate::romm_server::{Host, Level};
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
    /// For the tests that compare the games with the ones of v4.0.0
    pub fn describe(&self) -> Vec<u8> {
        let text = |text: &[u8]| String::from_utf8_lossy(text).into_owned();
        let mut line = format!("{}|{}|{}", self.rom_id, self.file_id, self.size);
        for name in [&self.file_name, &self.kind, &self.folder_name] {
            line += &format!("|{}", text(name));
        }
        for part in &self.parts {
            let path = text(&part.path);
            line += &format!("|{}:{path}:{}:{}", part.id, part.size, part.rom_id);
        }
        for disc in &self.discs {
            line += &format!("|disc {}", text(disc));
        }
        for (media, (url, file)) in self.media_url.iter().zip(&self.media_file).enumerate() {
            if !url.is_empty() || !file.is_empty() {
                line += &format!("|{media}={}>{}", text(url), text(file));
            }
        }
        line.into()
    }

    pub fn kind_is(&self, kind: &[u8]) -> bool {
        self.kind == kind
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
    /// What is kept of the server
    folder: Vec<u8>,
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

/// Forgets everything.
pub(crate) fn begin() {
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

pub(crate) fn add_system(name: &[u8], full_name: &[u8], system_path: &[u8], extensions: &[u8]) {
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

/// A system of `es_systems.cfg`
pub struct System<'a> {
    pub name: &'a [u8],
    pub full_name: &'a [u8],
    /// Of its games
    pub path: &'a [u8],
    /// Separated by spaces
    pub extensions: &'a [u8],
}

/// Before ES makes its systems: reads what is kept of the library of the server.
pub fn prepare(host: &dyn Host, systems: &[System]) {
    begin();
    for system in systems {
        add_system(
            system.name,
            system.full_name,
            system.path,
            system.extensions,
        );
    }
    let config = Config::load(host);
    let has_library = config.is_usable() && read_library(host, &config);
    romm_demand::configure(host, &config);
    romm_collections::apply(host, &config, has_library);
    if has_library {
        let (systems, covers) = with(|catalog| {
            let covers = &catalog.cached_media[Media::Cover as usize];
            (catalog.systems_with_games.len(), covers.len())
        });
        let line = format!("RomM: library snapshot for {systems} systems, {covers} cached covers");
        host.log(Level::Info, line.as_bytes());
    }
}

/// Finds the systems with games, the medias that are there and the favorites. False if there is no library yet.
fn read_library(host: &dyn Host, config: &Config) -> bool {
    let folder = config.cache_folder(host);
    let library = [&folder[..], b"/library"].concat();
    if !is_directory(&library) {
        return false;
    }
    with_mut(|catalog| {
        for name in directory_names(&library) {
            let system = path::stem(&name).to_vec();
            let is_library = case::lower(path::extension(&name, true)) == b".xml";
            if is_library && !config.hidden_systems.contains(&system) {
                catalog.systems_with_games.insert(system);
            }
        }
        catalog.image_media = image_media(&config.image).map_or(-1, |image| image as i32);
        for (media, files) in catalog.cached_media.iter_mut().enumerate() {
            files.extend(directory_names(&media_folder(&folder, media)));
        }
        if config.sync_favorites {
            let snapshot = [&folder[..], b"/collections.xml"].concat();
            let collections = romm_collections::read_snapshot_file(to_path(&snapshot));
            let favorites = collections.unwrap_or_default().into_iter();
            for (system, file) in favorites
                .filter(|collection| collection.favorite)
                .flat_map(|collection| collection.games)
            {
                catalog
                    .favorite_keys
                    .insert([&system[..], b"/", &file].concat());
            }
        }
        catalog.folder = folder;
        catalog.active = !catalog.systems_with_games.is_empty();
    });
    true
}

fn media_folder(server: &[u8], media: usize) -> Vec<u8> {
    [server, b"/", MEDIAS[media].folder.as_bytes()].concat()
}

pub fn is_active() -> bool {
    with(|catalog| catalog.active)
}

/// What is kept of the games of a system
pub fn snapshot(system: &[u8]) -> Vec<u8> {
    with(|catalog| [&catalog.folder[..], b"/library/", system, b".xml"].concat())
}

pub fn has_games_for(system: &[u8]) -> bool {
    with(|catalog| catalog.active && catalog.systems_with_games.contains(system))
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

pub fn image_media_shown() -> i32 {
    with(|catalog| catalog.image_media)
}

pub fn media_dir(media: usize) -> Vec<u8> {
    with(|catalog| media_folder(&catalog.folder, media))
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
    use crate::romm_server::fake::FakeHost;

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
        let settings = [
            ("romm.hiddensystems", "hide"),
            ("romm.image", "cover"),
            ("romm.favorites", "1"),
        ];
        let host = FakeHost::paired("romm-catalog", &settings);
        let config = Config::load(&host);
        let folder = config.cache_folder(&host);
        let folder = String::from_utf8(folder).unwrap();
        let folder = folder.replace(&format!("{}/", host.text_folder()), "");
        let snes = System {
            name: b"snes",
            full_name: b"Super NES",
            path: b"/roms/snes",
            extensions: b".sfc",
        };
        prepare(&host, std::slice::from_ref(&snes));
        assert!(!is_active());
        assert!(host.lines.lock().unwrap().is_empty());

        for name in [
            "snes.xml",
            "nes.XML",
            "readme.txt",
            "hide.xml",
            ".hidden.xml",
        ] {
            host.write(&format!("{folder}/library/{name}"), "<rommLibrary/>");
        }
        let covers = format!("{folder}/{}", MEDIAS[0].folder);
        host.write(&format!("{covers}/1.png"), "");
        host.write(&format!("{covers}/.hidden.png"), "");
        host.write(
            &format!("{folder}/collections.xml"),
            r#"<rommCollections version="1"><collection key="c1" smart="false" favorite="true" name="F"><game system="snes" file="a.sfc"/></collection><collection key="c2" smart="false" name="G"><game system="nes" file="b.nes"/></collection></rommCollections>"#,
        );
        prepare(&host, std::slice::from_ref(&snes));
        assert!(is_active() && has_games_for(b"snes") && has_games_for(b"nes"));
        assert!(!has_games_for(b"hide"));
        assert!(!has_games_for(b".hidden"));
        let cover = Media::Cover as usize;
        assert!(is_cached(cover, b"1.png"));
        assert!(!is_cached(cover, b".hidden.png"));
        assert!(!is_cached(cover, b"2.png"));
        assert!(is_favorite(b"snes", b"a.sfc"));
        assert!(!is_favorite(b"nes", b"b.nes"));
        assert_eq!(image_media_shown(), cover as i32);
        assert_eq!(media_dir(cover), host.path(&covers));
        assert_eq!(
            snapshot(b"nes"),
            host.path(&format!("{folder}/library/nes.xml"))
        );
        assert_eq!(
            FakeHost::taken(&host.lines),
            ["Info RomM: library snapshot for 2 systems, 1 cached covers"]
        );

        // The favorites and the image are choices of the player
        let host = FakeHost {
            settings: [("romm.enabled", "1"), ("romm.url", "http://romm/")].into(),
            folder: host.folder.clone(),
            ..FakeHost::default()
        };
        prepare(&host, &[]);
        assert!(has_games_for(b"hide"));
        assert!(!is_favorite(b"snes", b"a.sfc"));
        assert_eq!(image_media_shown(), -1);

        // RomM is off
        let host = FakeHost {
            folder: host.folder.clone(),
            ..FakeHost::default()
        };
        prepare(&host, &[]);
        assert!(!is_active());
        fs::remove_dir_all(&host.folder).unwrap();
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
        assert_eq!(game.playlist_part(), Some(&b"Game.m3u"[..]));
        game.kind = b"loose".to_vec();
        assert_eq!(game.playlist_part(), None);
    }
}
