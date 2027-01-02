//! Injection of the snapshot of a `RomM` server into a system of ES: which games are added, which ones are already on
//! the device, their metadata, their cached medias and their favorites.

use crate::disk::to_path;
use crate::metadata::Id;
use crate::path;
use crate::romm_catalog;
use crate::romm_catalog_state::{self as state, RemoteGame};
use crate::romm_medias::MEDIAS;
use crate::romm_server::{Host, Level};

/// The games of a system of ES
pub trait Games {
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

fn media_path(
    record: &romm_catalog::Record,
    index: usize,
    field: Id,
    stale: bool,
    cache: &[u8],
    host: &impl Games,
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
    host: &impl Games,
    game: usize,
) {
    let mut cache = cache_root.to_vec();
    cache.push(b'/');
    for (index, info) in MEDIAS.iter().enumerate() {
        if !info.is_image_only {
            media_path(record, index, info.field, stale, &cache, host, game);
        }
    }
    let image = state::image_media_shown();
    if let Ok(index) = usize::try_from(image) {
        // The image shown is a copy of any media: a box or a marquee goes to its own field and to this one
        media_path(record, index, Id::Image, stale, &cache, host, game);
    }
}

fn apply_extras(system: &[u8], file_name: &[u8], host: &impl Games, game: usize) {
    if state::is_favorite(system, file_name) {
        host.set_metadata(game, Id::Favorite as i32, b"true");
        host.reset_changed(game);
    }
}

/// Adds the games of the server to a system, whose folder is `start_path`. `after_gamelist`: its `gamelist.xml` was
/// read, and it is the only source of its games.
pub fn inject(
    ui: &dyn Host,
    system: &[u8],
    start_path: &[u8],
    after_gamelist: bool,
    host: &impl Games,
) {
    if !state::has_games_for(system) {
        return;
    }
    let snapshot = state::snapshot(system);
    let Some(records) = romm_catalog::read_snapshot_file(to_path(&snapshot)) else {
        let line = [b"RomM: unable to parse ", &snapshot[..]].concat();
        return ui.log(Level::Error, &line);
    };
    let cache_root = &ui.cache_folder()[..];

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

    let end = format!(" : {added} remote games added");
    ui.log(Level::Info, &[b"RomM: ", system, end.as_bytes()].concat());
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::romm_account::Config;
    use crate::romm_catalog::{Part, Record};
    use crate::romm_medias::Media;
    use crate::romm_server::fake::FakeHost;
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

    impl Games for TestHost {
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

    const SNES: state::System = state::System {
        name: b"snes",
        full_name: b"Super NES",
        path: b"/roms/snes",
        extensions: b".sfc",
    };

    /// The rest of ES, and what is kept of its server
    fn ready(name: &str, settings: &[(&'static str, &'static str)]) -> (FakeHost, String) {
        let ui = FakeHost::paired(&format!("romm-{name}"), settings);
        let folder = String::from_utf8(Config::load(&ui).cache_folder(&ui)).unwrap();
        let folder = folder.replace(&format!("{}/", ui.text_folder()), "");
        (ui, folder)
    }

    #[test]
    fn injects_records_and_keeps_local_games() {
        let _guard = state::test_lock();
        let (ui, folder) = ready(
            "inject",
            &[("romm.image", "cover"), ("romm.favorites", "1")],
        );
        ui.write(&format!("{folder}/library/snes.xml"), "<rommLibrary/>");
        ui.write(&format!("{folder}/{}/1.png", MEDIAS[0].folder), "");
        ui.write(
            &format!("{folder}/collections.xml"),
            r#"<rommCollections version="1"><collection key="c1" smart="false" favorite="true" name="F"><game system="snes" file="Game.sfc"/></collection></rommCollections>"#,
        );
        state::prepare(&ui, &[SNES]);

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

        let snapshot = state::snapshot(b"snes");
        let records = [record, local, playlist_disc, bad_name, multi];
        assert!(romm_catalog::write_snapshot(
            to_path(&snapshot),
            b"snes",
            &records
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

        FakeHost::taken(&ui.lines);
        inject(&ui, b"snes", b"/roms/snes", false, &host);
        assert_eq!(
            FakeHost::taken(&ui.lines),
            ["Info RomM: snes : 2 remote games added"]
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
            Some(&ui.path(&format!("{folder}/{}/1.png", MEDIAS[0].folder)))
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

        fs::remove_file(to_path(&snapshot)).unwrap();
        inject(&ui, b"snes", b"/roms/snes", false, &host);
        assert!(ui.lines.lock().unwrap()[0].starts_with("Error RomM: unable to parse "));
        inject(&ui, b"nes", b"/roms/nes", false, &host);
        assert_eq!(ui.lines.lock().unwrap().len(), 1);
        fs::remove_dir_all(&ui.folder).unwrap();
    }

    /// The image shown fills its own field and the image.
    #[test]
    fn the_image_shown() {
        let _guard = state::test_lock();
        let mut record = Record {
            rom_id: 7,
            system: b"snes".to_vec(),
            file_name: b"Game.sfc".to_vec(),
            ..Record::default()
        };
        record.media_file = std::array::from_fn(|_| b"1.png".to_vec());
        let images = MEDIAS.iter().enumerate();
        for (index, info) in images.filter(|(_, info)| info.can_be_image) {
            let (ui, folder) = ready("image", &[("romm.image", info.key)]);
            for media in MEDIAS {
                ui.write(&format!("{folder}/{}/1.png", media.folder), "");
            }
            ui.write(&format!("{folder}/library/snes.xml"), "");
            state::prepare(&ui, &[SNES]);
            let records = std::slice::from_ref(&record);
            let snapshot = state::snapshot(b"snes");
            assert!(romm_catalog::write_snapshot(
                to_path(&snapshot),
                b"snes",
                records
            ));
            let host = TestHost::new();
            inject(&ui, b"snes", b"/roms/snes", false, &host);

            let path = [&state::media_dir(index)[..], b"/1.png"].concat();
            let metadata = host.metadata.borrow();
            let image = metadata.get(&(101, Id::Image as i32));
            assert_eq!(image, Some(&path), "{}", info.key);
            if !info.is_image_only {
                // the two mixes have the same field: the last one fills it
                let field = (101, info.field as i32);
                assert!(metadata.contains_key(&field), "{}", info.key);
            }
            fs::remove_dir_all(&ui.folder).unwrap();
        }
    }

    /// A game of the server that `gamelist.xml` already has: a picture chosen by the player stays, and a picture of the
    /// cache is the one of today.
    #[test]
    fn pictures_of_the_gamelist() {
        let _guard = state::test_lock();
        let (ui, folder) = ready("gamelist", &[("romm.image", "cover")]);
        ui.write(&format!("{folder}/library/snes.xml"), "");
        ui.write(&format!("{folder}/{}/2.png", MEDIAS[0].folder), "");
        state::prepare(&ui, &[SNES]);
        let mut record = Record {
            rom_id: 7,
            system: b"snes".to_vec(),
            file_name: b"Game.sfc".to_vec(),
            ..Record::default()
        };
        record.media_file[Media::Cover as usize] = b"2.png".to_vec();
        let records = std::slice::from_ref(&record);
        let snapshot = state::snapshot(b"snes");
        assert!(romm_catalog::write_snapshot(
            to_path(&snapshot),
            b"snes",
            records
        ));

        let today = ui.path(&format!("{folder}/{}/2.png", MEDIAS[0].folder));
        let before = ui.path(&format!("{folder}/{}/1.png", MEDIAS[0].folder));
        let cases = [
            (&b"/images/mine.png"[..], &b"/images/mine.png"[..]),
            (&before, &today),
            (b"", &today),
        ];
        for (image, expected) in cases {
            let mut host = TestHost::new();
            let path = b"/roms/snes/Game.sfc".to_vec();
            host.existing.insert(path, (2, 50));
            let field = (50, Id::Image as i32);
            host.metadata.borrow_mut().insert(field, image.to_vec());
            inject(&ui, b"snes", b"/roms/snes", true, &host);
            assert_eq!(*host.remote.borrow(), [50]);
            assert_eq!(host.metadata.borrow()[&field], expected);
            assert!(!host.was_changed(50));
        }
        fs::remove_dir_all(&ui.folder).unwrap();
    }
}
