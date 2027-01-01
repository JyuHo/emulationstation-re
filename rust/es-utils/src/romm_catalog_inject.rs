//! Injection of the snapshot of a `RomM` server into a system of ES: which games are added, which ones are already on
//! the device, their metadata, their cached medias and their favorites.

use crate::metadata::Id;
use crate::os::OsStrExt;
use crate::path;
use crate::romm_catalog;
use crate::romm_catalog_state::{self as state, RemoteGame};
use crate::romm_medias::MEDIAS;
use std::ffi::OsStr;
use std::path::Path;

/// What the injection does to the games of ES: they are in C++, so it asks through these callbacks.
pub trait Host {
    /// 0 when there is no entry at this path, 1 when it is not a game, 2 when it is a game.
    fn existing_kind(&self, path: &[u8]) -> u8;
    /// The game at this path, or 0.
    fn game_of(&self, path: &[u8]) -> usize;
    /// Creates the game at this path (or finds it), or 0 if the system cannot load it.
    fn create_game(&self, path: &[u8]) -> usize;
    fn file_exists(&self, path: &[u8]) -> bool;
    fn set_remote(&self, game: usize);
    fn set_metadata(&self, game: usize, field: i32, value: &[u8]);
    fn get_metadata(&self, game: usize, field: i32) -> Vec<u8>;
    fn was_changed(&self, game: usize) -> bool;
    fn reset_changed(&self, game: usize);
    fn convert_genre(&self, game: usize);
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Result {
    /// The snapshot could be read
    pub parsed: bool,
    pub added: usize,
}

fn media_path(
    record: &romm_catalog::Record,
    index: usize,
    field: Id,
    stale: bool,
    cache: &[u8],
    host: &impl Host,
    game: usize,
) {
    let file = &record.media_file[index];
    if file.is_empty() || !state::is_cached(index, file) {
        return;
    }
    let field = field as i32;
    let current = host.get_metadata(game, field);
    if !stale || current.is_empty() || current.starts_with(cache) {
        let mut path = state::media_dir(index);
        path.push(b'/');
        path.extend_from_slice(file);
        host.set_metadata(game, field, &path);
    }
}

fn apply_media(
    record: &romm_catalog::Record,
    stale: bool,
    cache_root: &[u8],
    host: &impl Host,
    game: usize,
) {
    let mut cache = cache_root.to_vec();
    cache.push(b'/');
    for (index, info) in MEDIAS.iter().enumerate() {
        if !info.is_image_only {
            media_path(record, index, info.field, stale, &cache, host, game);
        }
    }
    let image = state::image_media();
    if let Ok(index) = usize::try_from(image) {
        // The image shown is a copy of any media: a box or a marquee goes to its own field and to this one
        media_path(record, index, Id::Image, stale, &cache, host, game);
    }
}

fn apply_extras(system: &[u8], file_name: &[u8], host: &impl Host, game: usize) {
    if state::is_favorite(system, file_name) {
        host.set_metadata(game, Id::Favorite as i32, b"true");
        host.reset_changed(game);
    }
}

/// Injects the snapshot records of `system` in the game list. `start_path` is the folder of the system, `cache_root`
/// the root of the cache of RomM.
pub fn inject(
    system: &[u8],
    start_path: &[u8],
    snapshot_file: &[u8],
    after_gamelist: bool,
    cache_root: &[u8],
    host: &impl Host,
) -> Result {
    let Some(records) =
        romm_catalog::read_snapshot_file(Path::new(OsStr::from_bytes(snapshot_file)))
    else {
        return Result::default();
    };

    let mut added = 0;
    for record in &records {
        // A disc listed by a loose playlist: the playlist is the game
        if record.in_playlist > 0 {
            continue;
        }

        // Never let a server-provided name escape the system folder
        let file_name = path::file_name(&record.file_name);
        if file_name.is_empty() || file_name == b"." || file_name == b".." {
            continue;
        }

        let joined = [start_path, b"/", file_name].concat();
        let game_path = path::generic(&joined);
        let game_path = game_path.as_ref();

        let mut remote = RemoteGame::from_record(record);
        remote.file_name = file_name.to_vec();

        let existing = host.existing_kind(game_path);
        if existing != 0 {
            // Normal mode: this entry comes from the disk scan, the local file wins.
            // ParseGamelistOnly mode: it may come from a gamelist.xml entry (user data saved
            // on a remote game): keep its metadata, flag it remote if the file is missing.
            if after_gamelist && existing == 2 && !host.file_exists(game_path) {
                let game = host.game_of(game_path);
                if game != 0 {
                    host.set_remote(game);
                    state::register_remote(game_path, remote.clone());

                    let changed = host.was_changed(game);
                    apply_media(record, true, cache_root, host, game);
                    if !changed {
                        host.reset_changed(game);
                    }
                }
            }

            if existing == 2 {
                let game = host.game_of(game_path);
                if game != 0 {
                    apply_extras(system, file_name, host, game);
                    state::set_known(game_path, remote, record.rom_id);
                }
            }

            continue;
        }

        // In ParseGamelistOnly mode the disk is not scanned: a local file absent from gamelist.xml stays local
        if after_gamelist && host.file_exists(game_path) {
            continue;
        }

        let game = host.create_game(game_path);
        if game == 0 {
            continue; // unknown extension for this system, outside its folder, or arcade asset
        }

        host.set_remote(game);

        let fields: [(Id, &[u8]); 8] = [
            (Id::Name, &record.name),
            (Id::Desc, &record.desc),
            (Id::ReleaseDate, &record.release_date),
            (Id::Developer, &record.developer),
            (Id::Publisher, &record.publisher),
            (Id::Genre, &record.genre),
            (Id::Players, &record.players),
            (Id::Rating, &record.rating),
        ];
        for (field, value) in fields {
            if !value.is_empty() {
                host.set_metadata(game, field as i32, value);
            }
        }

        // RetroAchievements: trophy icon, "has achievements" filter, saved to gamelist.xml after download
        if record.cheevos_id > 0 {
            host.set_metadata(
                game,
                Id::CheevosId as i32,
                record.cheevos_id.to_string().as_bytes(),
            );
        }
        if !record.cheevos_hash.is_empty() {
            host.set_metadata(game, Id::CheevosHash as i32, &record.cheevos_hash);
        }

        apply_media(record, false, cache_root, host, game);
        apply_extras(system, file_name, host, game);

        host.convert_genre(game);

        // Injected data must never be written into the user's gamelist.xml
        host.reset_changed(game);

        state::register_remote(game_path, remote.clone());
        state::set_known(game_path, remote, record.rom_id);
        added += 1;
    }

    Result {
        parsed: true,
        added,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::romm_catalog::{Part, Record};
    use crate::romm_medias::Media;
    use std::cell::{Cell, RefCell};
    use std::collections::{BTreeMap, HashMap};
    use std::fs;

    struct TestHost {
        existing: HashMap<Vec<u8>, (u8, usize)>,
        files: Vec<Vec<u8>>,
        next_game: Cell<usize>,
        metadata: RefCell<BTreeMap<(usize, i32), Vec<u8>>>,
        changed: RefCell<BTreeMap<usize, bool>>,
        remote: RefCell<Vec<usize>>,
        genres: RefCell<Vec<usize>>,
    }

    impl TestHost {
        fn new() -> Self {
            TestHost {
                existing: HashMap::new(),
                files: Vec::new(),
                next_game: Cell::new(100),
                metadata: RefCell::new(BTreeMap::new()),
                changed: RefCell::new(BTreeMap::new()),
                remote: RefCell::new(Vec::new()),
                genres: RefCell::new(Vec::new()),
            }
        }
    }

    impl Host for TestHost {
        fn existing_kind(&self, path: &[u8]) -> u8 {
            self.existing.get(path).map_or(0, |entry| entry.0)
        }
        fn game_of(&self, path: &[u8]) -> usize {
            self.existing.get(path).map_or(0, |entry| entry.1)
        }
        fn create_game(&self, path: &[u8]) -> usize {
            let _ = path;
            let handle = self.next_game.get() + 1;
            self.next_game.set(handle);
            handle
        }
        fn file_exists(&self, path: &[u8]) -> bool {
            self.files.iter().any(|file| file == path)
        }
        fn set_remote(&self, game: usize) {
            self.remote.borrow_mut().push(game);
        }
        fn set_metadata(&self, game: usize, field: i32, value: &[u8]) {
            self.metadata
                .borrow_mut()
                .insert((game, field), value.to_vec());
            self.changed.borrow_mut().insert(game, true);
        }
        fn get_metadata(&self, game: usize, field: i32) -> Vec<u8> {
            self.metadata
                .borrow()
                .get(&(game, field))
                .cloned()
                .unwrap_or_default()
        }
        fn was_changed(&self, game: usize) -> bool {
            self.changed.borrow().get(&game).copied().unwrap_or(false)
        }
        fn reset_changed(&self, game: usize) {
            self.changed.borrow_mut().insert(game, false);
        }
        fn convert_genre(&self, game: usize) {
            self.genres.borrow_mut().push(game);
        }
    }

    #[test]
    fn injects_records_and_keeps_local_games() {
        let _guard = state::test_lock();
        let root = std::env::temp_dir().join(format!("es-catalog-inject-{}", std::process::id()));
        let _ = fs::remove_dir_all(&root);
        let library = root.join("library");
        let covers = root.join("covers");
        fs::create_dir_all(&library).unwrap();
        fs::create_dir_all(&covers).unwrap();
        fs::write(library.join("snes.xml"), b"<rommLibrary/>").unwrap();
        fs::write(covers.join("1.png"), b"").unwrap();
        let collections = root.join("collections.xml");
        fs::write(
            &collections,
            br#"<rommCollections version="1"><collection key="c1" smart="false" favorite="true" name="F"><game system="snes" file="Game.sfc"/></collection></rommCollections>"#,
        )
        .unwrap();
        let base = root.to_string_lossy().into_owned().into_bytes();
        let mut dirs = vec![Vec::new(); crate::romm_medias::COUNT];
        dirs[Media::Cover as usize] = covers.to_string_lossy().into_owned().into_bytes();
        let dir_views: Vec<&[u8]> = dirs.iter().map(Vec::as_slice).collect();
        state::begin();
        state::add_system(b"snes", b"Super NES", b"/roms/snes", b".sfc");
        assert!(state::prepare_library(&state::Library {
            usable: true,
            base_url: &base,
            library_dir: library.to_string_lossy().as_bytes(),
            collections_snapshot: collections.to_string_lossy().as_bytes(),
            media_dirs: &dir_views,
            hidden_systems: &[],
            image: Media::Cover as i32,
            sync_favorites: true,
        }));

        let mut record = Record {
            rom_id: 7,
            file_id: 9,
            size: 42,
            system: b"snes".to_vec(),
            file_name: b"Game.sfc".to_vec(),
            name: b"Sonic".to_vec(),
            genre: b"Platform".to_vec(),
            cheevos_id: 12,
            ..Record::default()
        };
        record.media_file[Media::Cover as usize] = b"1.png".to_vec();
        let mut local = record.clone();
        local.rom_id = 8;
        local.file_name = b"Local.sfc".to_vec();
        local.name = b"Local game".to_vec();
        let mut playlist_disc = record.clone();
        playlist_disc.rom_id = 9;
        playlist_disc.file_name = b"Disc.cue".to_vec();
        playlist_disc.in_playlist = 7;
        let mut bad_name = record.clone();
        bad_name.rom_id = 10;
        bad_name.file_name = b"..".to_vec();
        let mut multi = record.clone();
        multi.rom_id = 11;
        multi.file_name = b"Pack.zip".to_vec();
        multi.kind = b"m3u".to_vec();
        multi.parts = vec![Part {
            id: 5,
            path: b"a.cue".to_vec(),
            size: 1,
            rom_id: 0,
        }];

        let snapshot = root.join("snes-snapshot.xml");
        assert!(romm_catalog::write_snapshot(
            &snapshot,
            b"snes",
            &[record, local, playlist_disc, bad_name, multi]
        ));

        let mut host = TestHost::new();
        host.existing
            .insert(b"/roms/snes/Local.sfc".to_vec(), (2, 50));
        host.metadata.borrow_mut().insert(
            (50, Id::Image as i32),
            b"/userdata/images/local.png".to_vec(),
        );
        host.metadata
            .borrow_mut()
            .insert((50, Id::Name as i32), b"Local game".to_vec());

        let cache_root = root.join("cache");
        fs::create_dir_all(&cache_root).unwrap();
        let result = inject(
            b"snes",
            b"/roms/snes",
            snapshot.to_string_lossy().as_bytes(),
            false,
            cache_root.to_string_lossy().as_bytes(),
            &host,
        );
        assert_eq!(
            result,
            Result {
                parsed: true,
                added: 2
            }
        );
        assert_eq!(
            host.metadata.borrow().get(&(101, Id::Name as i32)),
            Some(&b"Sonic".to_vec())
        );
        assert_eq!(
            host.metadata.borrow().get(&(101, Id::Favorite as i32)),
            Some(&b"true".to_vec())
        );
        assert_eq!(
            host.metadata.borrow().get(&(101, Id::Image as i32)),
            Some(&format!("{}/1.png", covers.to_string_lossy()).into_bytes())
        );
        assert_eq!(
            host.metadata.borrow().get(&(101, Id::CheevosId as i32)),
            Some(&b"12".to_vec())
        );
        assert_eq!(host.genres.borrow().as_slice(), [101, 102]);
        assert_eq!(state::get_rom_id(b"/roms/snes/Game.sfc"), 7);
        assert_eq!(state::get_rom_id(b"/roms/snes/Local.sfc"), 8);
        assert!(state::get_rom_id(b"/roms/snes/Pack.zip") == 11);
        let known = state::get_known_game(b"/roms/snes/Game.sfc").unwrap();
        assert_eq!(known.file_id, 9);
        assert_eq!(known.media_file[0], b"1.png");
        // the local game keeps its own image and gets the RomM favorite
        assert_eq!(
            host.metadata
                .borrow()
                .get(&(50, Id::Image as i32))
                .map(Vec::as_slice),
            Some(&b"/userdata/images/local.png"[..])
        );

        let missing = inject(
            b"snes",
            b"/roms/snes",
            b"/no/such.xml",
            false,
            cache_root.to_string_lossy().as_bytes(),
            &host,
        );
        assert_eq!(missing, Result::default());
        fs::remove_dir_all(&root).unwrap();
    }

    /// Any media can be the image shown: it fills its own field and the image.
    #[test]
    fn the_image_shown_can_be_any_media() {
        let _guard = state::test_lock();
        let root = std::env::temp_dir().join(format!("es-catalog-image-{}", std::process::id()));
        let _ = fs::remove_dir_all(&root);
        let library = root.join("library");
        fs::create_dir_all(&library).unwrap();
        fs::write(library.join("snes.xml"), b"<rommLibrary/>").unwrap();
        let text = |path: &Path| path.to_string_lossy().into_owned().into_bytes();
        let snapshot = root.join("snes-snapshot.xml");
        let mut record = Record {
            rom_id: 7,
            system: b"snes".to_vec(),
            file_name: b"Game.sfc".to_vec(),
            ..Record::default()
        };
        let mut dirs = Vec::new();
        for (index, info) in MEDIAS.iter().enumerate() {
            let folder = root.join(info.folder);
            fs::create_dir_all(&folder).unwrap();
            fs::write(folder.join("1.png"), b"").unwrap();
            dirs.push(text(&folder));
            record.media_file[index] = b"1.png".to_vec();
        }
        let views: Vec<&[u8]> = dirs.iter().map(Vec::as_slice).collect();
        assert!(romm_catalog::write_snapshot(&snapshot, b"snes", &[record]));

        for (index, info) in MEDIAS.iter().enumerate() {
            state::begin();
            state::add_system(b"snes", b"Super NES", b"/roms/snes", b".sfc");
            assert!(state::prepare_library(&state::Library {
                usable: true,
                base_url: b"http://romm",
                library_dir: &text(&library),
                collections_snapshot: b"",
                media_dirs: &views,
                hidden_systems: &[],
                image: i32::try_from(index).unwrap(),
                sync_favorites: false,
            }));
            let host = TestHost::new();
            inject(
                b"snes",
                b"/roms/snes",
                &text(&snapshot),
                false,
                &text(&root),
                &host,
            );

            let path = [&dirs[index][..], b"/1.png"].concat();
            let metadata = host.metadata.borrow();
            let image = metadata.get(&(101, Id::Image as i32));
            assert_eq!(image, Some(&path), "{}", info.key);
            if !info.is_image_only {
                // the two mixes have the same field: the last one fills it
                assert!(
                    metadata.contains_key(&(101, info.field as i32)),
                    "{}",
                    info.key
                );
            }
        }
        fs::remove_dir_all(&root).unwrap();
    }
}
