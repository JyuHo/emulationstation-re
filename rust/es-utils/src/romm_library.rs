//! The synchronization of the library of `RomM`: the games, the collections, the BIOS files and the medias of the server
//! are kept in the cache. The lists of ES do not change: they read the cache the next time they are loaded.

use crate::disk::{self, to_path};
use crate::files::read_text;
use crate::json::Json;
use crate::json_view::View;
use crate::replace::{replace, Kind};
use crate::romm_account::Config;
use crate::romm_bios::{self, server_files};
use crate::romm_catalog;
use crate::romm_catalog_state::{defined_systems, system_extensions};
use crate::romm_collections::{self, Stored};
use crate::romm_library_games as games;
use crate::romm_library_medias as medias;
use crate::romm_platforms::server_platforms;
use crate::romm_server::{Client, Host, Level, Reply};
use crate::romm_sessions;
use crate::romm_sync_run::{changes, is_snapshot, is_stale_snapshot, Games};
use crate::romm_sync_state::{state_json, State as Saved};
use crate::settings_page::{tr, Label};
use std::collections::BTreeMap;
use std::sync::atomic::{AtomicBool, Ordering::SeqCst};
use std::sync::{Mutex, MutexGuard, PoisonError};
use std::thread::{self, JoinHandle};

/// Of the files of the library. It changes with what they have, or with the games that they keep.
const FORMAT: i32 = 18;

const NOT_CONFIGURED: Label = tr("NOT CONFIGURED");
pub(crate) const SYNCHRONIZING: Label = tr("SYNCHRONIZING...");
const CANCELLED: Label = tr("SYNCHRONIZATION CANCELLED");
const REJECTED: Label = tr("AUTHORIZATION REJECTED, PAIR THIS DEVICE AGAIN");
const UNREACHABLE: Label = tr("SERVER UNREACHABLE");
const INVALID: Label = tr("INVALID SERVER RESPONSE");
const NO_SYSTEM: Label = tr("NO EMULATIONSTATION SYSTEM CONFIGURED");
const NO_MATCH: Label = tr("NO MATCHING EMULATIONSTATION SYSTEM");
const NOT_WRITTEN: Label = tr("UNABLE TO WRITE THE LIBRARY SNAPSHOT");
const FAILED: Label = tr("SYNC FAILED");
const GAMES: Label = tr("GAMES");
const LIBRARY_UPDATED: Label = tr("ROMM LIBRARY UPDATED");
const COLLECTIONS_UPDATED: Label = tr("ROMM COLLECTIONS UPDATED");

/// What the pages of ES ask about the synchronization.
#[derive(Default)]
pub(crate) struct State {
    thread: Mutex<Option<JoinHandle<()>>>,
    status: Mutex<Vec<u8>>,
    is_running: AtomicBool,
    is_cancelled: AtomicBool,
}

static STATE: State = State {
    thread: Mutex::new(None),
    status: Mutex::new(Vec::new()),
    is_running: AtomicBool::new(false),
    is_cancelled: AtomicBool::new(false),
};

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

/// At the start of ES.
pub fn start(host: &'static dyn Host) {
    if Config::load(host).is_usable() {
        request(host);
    } else {
        *lock(&STATE.status) = host.translate(NOT_CONFIGURED.text);
    }
}

/// Synchronizes in another thread. False if it is already being done.
pub fn request(host: &'static dyn Host) -> bool {
    let mut thread = lock(&STATE.thread);
    if STATE.is_running.swap(true, SeqCst) {
        return false;
    }
    if let Some(ended) = thread.take() {
        let _ = ended.join();
    }
    STATE.is_cancelled.store(false, SeqCst);
    *lock(&STATE.status) = host.translate(SYNCHRONIZING.text);
    *thread = Some(thread::spawn(move || {
        let _running = Running(&STATE.is_running);
        host.lower_priority();
        synchronize(host, &STATE);
    }));
    true
}

/// Says that the thread ended, even if it panicked.
struct Running<'a>(&'a AtomicBool);

impl Drop for Running<'_> {
    fn drop(&mut self) {
        self.0.store(false, SeqCst);
    }
}

/// It stops a little later.
pub fn cancel() {
    STATE.is_cancelled.store(true, SeqCst);
}

/// Stops it, and waits for its end.
pub fn stop() {
    cancel();
    let thread = lock(&STATE.thread).take();
    if let Some(thread) = thread {
        let _ = thread.join();
    }
}

pub fn is_running() -> bool {
    STATE.is_running.load(SeqCst)
}

pub fn status() -> Vec<u8> {
    lock(&STATE.status).clone()
}

/// A system of ES that has games on the server
pub(crate) struct System {
    pub name: Vec<u8>,
    pub extensions: Vec<Vec<u8>>,
}

/// One synchronization
pub(crate) struct Run<'a> {
    pub host: &'a dyn Host,
    pub config: Config,
    pub client: Client<'a>,
    /// What is kept of this server
    pub folder: Vec<u8>,
    state: &'a State,
}

/// A date without its seconds
fn minutes(mut date: Vec<u8>) -> Vec<u8> {
    date.truncate(b"2026-12-31 10:00".len());
    date
}

/// What to show when the synchronization stops.
type Stop = Vec<u8>;

fn synchronize(host: &dyn Host, state: &State) {
    let config = Config::load(host);
    let result = if config.is_usable() {
        let client = config.client(host);
        let run = Run {
            host,
            folder: config.cache_folder(host),
            config,
            client,
            state,
        };
        run.synchronize()
    } else {
        Err(host.translate(NOT_CONFIGURED.text))
    };
    *lock(&state.status) = result.unwrap_or_else(|stop| stop);
}

impl Run<'_> {
    pub fn is_cancelled(&self) -> bool {
        self.state.is_cancelled.load(SeqCst)
    }

    pub fn cancel(&self) -> Option<&AtomicBool> {
        Some(&self.state.is_cancelled)
    }

    /// Shows a text and a number, for the player to see that the work goes on.
    pub fn tell(&self, label: Label, done: &str) {
        let text = [&self.host.translate(label.text), &b" "[..], done.as_bytes()].concat();
        *lock(&self.state.status) = text;
    }

    pub fn log(&self, level: Level, line: &str) {
        self.host.log(level, line.as_bytes());
    }

    pub fn path(&self, name: &str) -> Vec<u8> {
        [&self.folder[..], b"/", name.as_bytes()].concat()
    }

    /// The files of a folder of the cache
    pub fn files(&self, folder: &[u8]) -> Vec<Vec<u8>> {
        let files = disk::list(folder, None).into_iter();
        files
            .map(|file| file.path)
            .filter(|path| !disk::is_hidden(path))
            .collect()
    }

    /// Asks again when the server cannot be reached: the network can still be starting.
    pub fn ask(&self, path: &[u8], attempts: usize) -> Reply {
        let mut reply = self.client.get(path, self.cancel());
        for _ in 1..attempts {
            if reply.is_ok() || reply.is_cancelled || reply.is_unauthorized() {
                break;
            }
            for _ in 0..10 {
                if !self.is_cancelled() {
                    self.host.sleep(100);
                }
            }
            if self.is_cancelled() {
                break;
            }
            reply = self.client.get(path, self.cancel());
        }
        reply
    }

    fn stop(&self, label: Label) -> Stop {
        self.host.translate(label.text)
    }

    fn stop_with(&self, label: Label, detail: &[u8]) -> Stop {
        [&self.stop(label)[..], b" (", detail, b")"].concat()
    }

    /// The text to show at the end
    fn synchronize(&self) -> Result<Vec<u8>, Stop> {
        let (systems, platforms) = self.platforms()?;
        let previous = self.previous();
        let fetched = games::fetch(self, &systems, &platforms);
        if self.is_cancelled() {
            return Err(self.stop(CANCELLED));
        }
        let (games, newest) = fetched.map_err(|error| self.stop_with(FAILED, &error))?;
        self.write(&games)?;

        // The games are there: nothing that follows stops the synchronization
        let has_new_collections = self.collections(&games);
        self.firmware(&systems);
        let state = Saved {
            server: self.client.server.clone(),
            mapping: Vec::new(),
            watermark: newest,
            games: games.len().try_into().unwrap_or(i32::MAX),
            last_sync: minutes(self.host.local_time()),
            format: FORMAT,
        };
        let path = self.path("state.json");
        self.keep(&path, &state_json(&state), Kind::Usual);

        let (added, removed) = changes(&previous, &games);
        if added + removed > 0 {
            let counts = format!("+{added} / -{removed}");
            let text = self.stop_with(LIBRARY_UPDATED, counts.as_bytes());
            self.host.notify(&text);
        } else if has_new_collections {
            self.host.notify(&self.stop(COLLECTIONS_UPDATED));
        }
        if !self.is_cancelled() {
            romm_sessions::flush(self.host); // the ones of when the server was not there
        }
        medias::synchronize(self, &previous, &games);
        if !self.is_cancelled() && self.config.sync_saves {
            self.host.sync_saves();
        }

        let count = games.len();
        self.log(
            Level::Info,
            &format!("RomM: library synchronized: {count} games, {added} added, {removed} removed"),
        );
        Ok([count.to_string().as_bytes(), b" ", &self.stop(GAMES)].concat())
    }

    /// The systems of the platforms, by their number, and the platforms that have games.
    fn platforms(&self) -> Result<(BTreeMap<i32, System>, Vec<i32>), Stop> {
        let reply = self.ask(b"/api/platforms", 6);
        if self.is_cancelled() {
            return Err(self.stop(CANCELLED));
        }
        if reply.is_unauthorized() {
            return Err(self.stop(REJECTED));
        }
        if !reply.is_ok() {
            return Err(self.stop_with(UNREACHABLE, &reply.detail()));
        }
        let list = Json::parse(&reply.body).ok();
        let list = list.as_ref().map(View::root);
        let list = list.filter(|list| list.is_array());
        let list = list.ok_or_else(|| self.stop(INVALID))?;

        // the systems that the owner of the server chose: an old server does not have them
        let reply = self.client.get(b"/api/config", self.cancel());
        let config = Json::parse(&reply.body)
            .ok()
            .filter(|config| reply.is_ok() && View::root(config).is_object());
        let config = config.as_ref().map(View::root);

        let names = defined_systems();
        if names.is_empty() {
            return Err(self.stop(NO_SYSTEM));
        }
        let names: Vec<&[u8]> = names.iter().map(Vec::as_slice).collect();
        let (mut systems, mut platforms) = (BTreeMap::new(), Vec::new());
        for platform in server_platforms(list, config, &names) {
            if platform.id <= 0 {
                continue;
            }
            if platform.system.is_empty() {
                if platform.rom_count > 0 {
                    let text = b" has no matching system, skipped";
                    let line = [b"RomM: platform ", &platform.slug[..], text].concat();
                    self.host.log(Level::Info, &line);
                }
                continue;
            }
            if platform.rom_count > 0 {
                platforms.push(platform.id);
            }
            let extensions = system_extensions(&platform.system);
            let name = platform.system;
            systems.insert(platform.id, System { name, extensions });
        }
        if list.items().len() > 0 && systems.is_empty() {
            return Err(self.stop(NO_MATCH));
        }
        Ok((systems, platforms))
    }

    /// What the last synchronization kept, only to know what changed
    fn previous(&self) -> Games {
        let files = self.files(&self.path("library")).into_iter();
        files
            .filter(|file| is_snapshot(file))
            .filter_map(|file| romm_catalog::read_snapshot_file(to_path(&file)))
            .flatten()
            .map(|game| (game.rom_id, game))
            .collect()
    }

    /// Writes a file of the cache, that the lists of ES read.
    fn keep(&self, path: &[u8], text: &[u8], kind: Kind) -> bool {
        let is_written = replace(to_path(path), text, kind).is_ok();
        self.host.disk().forget(path);
        if !is_written {
            let line = [b"RomM: unable to write ", path].concat();
            self.host.log(Level::Error, &line);
        }
        is_written
    }

    /// One file for each system that has games. The other ones go away.
    fn write(&self, games: &Games) -> Result<(), Stop> {
        let mut systems: BTreeMap<&[u8], Vec<&romm_catalog::Record>> = BTreeMap::new();
        for game in games.values() {
            systems.entry(&game.system).or_default().push(game);
        }
        let folder = self.path("library");
        let _ = self.host.disk().create_folder(&folder);
        for (system, games) in &systems {
            let path = [&folder[..], b"/", system, b".xml"].concat();
            let text = romm_catalog::snapshot_xml(system, games.iter().copied());
            if !self.keep(&path, &text, Kind::Temporary) {
                return Err(self.stop(NOT_WRITTEN));
            }
        }
        for file in self.files(&folder) {
            if is_stale_snapshot(&file, &systems) {
                let _ = self.host.disk().remove(&file);
            }
        }
        Ok(())
    }

    /// The number of the user: the favorites are theirs, and the other users can share their collections.
    fn user(&self) -> Option<i64> {
        let reply = self.client.get(b"/api/users/me", self.cancel());
        let user = Json::parse(&reply.body).ok().filter(|_| reply.is_ok())?;
        let id = View::root(&user).get("id").whole();
        id.filter(|id| *id >= 0)
    }

    /// The collections with the games that ES shows, or nothing if the server does not give them.
    fn read_collections(&self, games: &Games) -> Option<Vec<Stored>> {
        let user = self.user();
        let mut collections = Vec::new();
        for (path, is_smart) in [
            (&b"/api/collections"[..], false),
            (b"/api/collections/smart", true),
        ] {
            let reply = self.client.get(path, self.cancel());
            if is_smart && reply.status == 404 {
                continue; // an old server
            }
            let list = Json::parse(&reply.body).ok().filter(|_| reply.is_ok())?;
            let list = View::root(&list);
            if !list.is_array() {
                return None;
            }
            for found in romm_collections::read(list, is_smart, user) {
                let ids = found.games.iter();
                let mut games: Vec<_> = ids
                    .filter_map(|id| games.get(id))
                    .map(|game| (game.system.clone(), game.file_name.clone()))
                    .collect();
                games.sort_unstable();
                collections.push(Stored {
                    key: found.key.into_bytes(),
                    smart: is_smart,
                    favorite: found.is_favorite,
                    mine: found.is_mine,
                    owner: found.owner.to_vec(),
                    name: found.name.to_vec(),
                    updated: found.updated.to_vec(),
                    games,
                });
            }
        }
        Some(collections)
    }

    /// Whether the collections changed.
    fn collections(&self, games: &Games) -> bool {
        let collections = self.read_collections(games);
        if self.is_cancelled() {
            return false;
        }
        let Some(collections) = collections else {
            let line = "RomM: unable to read collections, keeping the previous ones";
            self.log(Level::Warning, line);
            return false;
        };
        let path = self.path("collections.xml");
        let before = read_text(to_path(&path));
        let text = romm_collections::snapshot_xml(&collections);
        self.keep(&path, &text, Kind::Temporary);
        let count = collections.len();
        self.log(
            Level::Info,
            &format!("RomM: {count} collections on the server"),
        );
        read_text(to_path(&path)) != before
    }

    /// The BIOS files that ES can download before a game
    fn firmware(&self, systems: &BTreeMap<i32, System>) {
        if self.is_cancelled() {
            return;
        }
        let reply = self.client.get(b"/api/firmware", self.cancel());
        if !reply.is_ok() {
            if !reply.is_cancelled {
                let start = b"RomM: unable to read firmware, keeping the previous list (";
                let line = [&start[..], &reply.detail(), b")"].concat();
                self.host.log(Level::Warning, &line);
            }
            return;
        }
        let Ok(list) = Json::parse(&reply.body) else {
            return;
        };
        let list = View::root(&list);
        if !list.is_array() {
            return;
        }
        let record = |file: romm_bios::ServerFile| romm_bios::Record {
            id: file.id,
            platform_id: file.platform,
            system: systems
                .get(&file.platform)
                .map_or_else(Vec::new, |system| system.name.clone()),
            file_name: file.name.to_vec(),
            md5: file.md5,
            size: file.size,
        };
        let firmware: Vec<_> = server_files(list).map(record).collect();
        let text = romm_bios::snapshot_xml(&firmware);
        self.keep(&self.path("firmware.xml"), &text, Kind::Temporary);
        let count = firmware.len();
        self.log(
            Level::Info,
            &format!("RomM: {count} firmware files on the server"),
        );
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::change::Changer;
    use crate::romm_catalog_state::{add_system, begin, test_lock};
    use crate::romm_config::server_cache_name;
    use crate::romm_server::fake::FakeHost;
    use std::fs;

    const PLATFORMS: &str = r#"[{"id":1,"slug":"snes","fs_slug":"snes","rom_count":3},
        {"id":2,"slug":"strange","fs_slug":"strange","rom_count":1},{"id":3,"slug":"nes","fs_slug":"nes","rom_count":0}]"#;

    fn game(id: i32, name: &str) -> String {
        format!(
            r#"{{"id":{id},"platform_id":1,"fs_name":"{name}.sfc","fs_extension":"sfc","name":"{name}","updated_at":"2026-07-01T10:00:0{id}Z",
            "path_cover_small":"/assets/romm/resources/{id}/small.png?ts=1","files":[{{"id":{id},"file_name":"{name}.sfc","file_size_bytes":5}}]}}"#
        )
    }

    fn page(games: &[String], total: usize) -> String {
        format!(r#"{{"items":[{}],"total":{total}}}"#, games.join(","))
    }

    fn paired(name: &str) -> FakeHost {
        let settings = [("romm.sync.cover", "1"), ("romm.syncsaves", "1")];
        let host = FakeHost::paired(name, &settings);
        begin();
        let roms = [&host.folder()[..], b"/roms"].concat();
        add_system(b"snes", b"Super Nintendo", &roms, b".sfc");
        add_system(b"nes", b"Nintendo", b"", b".nes");
        host
    }

    fn run(host: &FakeHost) -> String {
        let state = State::default();
        synchronize(host, &state);
        assert!(host.answers.lock().unwrap().is_empty());
        let status = lock(&state.status).clone();
        String::from_utf8(status).unwrap()
    }

    #[test]
    fn a_whole_library() {
        let _lock = test_lock();
        let host = paired("library");
        fs::create_dir_all(host.folder.join("roms")).unwrap();
        fs::write(host.folder.join("roms/Here.sfc"), b"").unwrap();
        let folder = [b"cache/", &server_cache_name(b"http://romm")[..]].concat();
        let folder = host.folder.join(String::from_utf8(folder).unwrap());
        let read = |name: &str| fs::read_to_string(folder.join(name)).unwrap_or_default();

        host.answer(200, PLATFORMS);
        host.answer(404, "");
        host.answer(200, &page(&[game(1, "Far"), game(2, "Here")], 3));
        host.answer(404, "");
        host.answer(200, &page(&[game(3, "Other")], 3));
        host.answer(200, r#"{"id":5}"#);
        host.answer(
            200,
            r#"[{"id":1,"name":"Best","user_id":5,"is_favorite":true,"rom_ids":[3,1,99]}]"#,
        );
        host.answer(404, "");
        host.answer(
            200,
            r#"[{"id":7,"platform_id":1,"file_name":"bios.bin","md5_hash":"AB","file_size_bytes":3}]"#,
        );
        host.answer(200, "image");
        host.answer(200, "image");
        assert_eq!(run(&host), "3 games");
        let asked = host.asked();
        assert_eq!(asked[0], "/api/platforms");
        assert_eq!(
            asked[3],
            "/api/roms/media?include_shadowed=true&limit=2&rom_ids=1&rom_ids=2"
        );
        assert_eq!(asked.len(), 11);
        let notices = [
            "romm library updated (+3 / -0)",
            "romm media downloaded (2)",
            "saves",
        ];
        assert_eq!(FakeHost::taken(&host.notices), notices);
        let lines = FakeHost::taken(&host.lines);
        for line in [
            "Info RomM: platform strange has no matching system, skipped",
            "Info RomM: server without /api/roms/media, media taken as recorded",
            "Info RomM: 1 collections on the server",
            "Info RomM: 1 firmware files on the server",
            "Info RomM: media cache 0 MB, limit 2048 MB, 0 evicted, 2 to download",
            "Info RomM: library synchronized: 3 games, 3 added, 0 removed",
        ] {
            assert!(lines.iter().any(|found| found == line), "{line}: {lines:?}");
        }
        assert!(read("library/snes.xml").contains("Other.sfc"));
        let collections = read("collections.xml");
        let games = ["Far.sfc", "Other.sfc"].map(|name| collections.find(name).unwrap());
        assert!(games[0] < games[1]);
        assert!(read("firmware.xml").contains("bios.bin"));
        let state = read("state.json");
        assert!(state.contains(r#""watermark": 1782900003"#), "{state}");
        assert!(state.contains(r#""games": 3"#));

        // a game less, a cover that changed, and a system that has no game any more
        fs::write(folder.join("library/nes.xml"), "<rommLibrary/>").unwrap();
        host.answer(200, PLATFORMS);
        host.answer(200, r#"{"PLATFORMS_BINDING":{}}"#);
        let changed = game(1, "Far").replace("ts=1", "ts=2");
        host.answer(200, &page(&[changed, game(2, "Here")], 2));
        host.answer(
            200,
            r#"{"items":[{"rom_id":1,"media":[{"path":"1/small.png","size_bytes":5}]}]}"#,
        );
        host.answer(500, "");
        host.answer(500, "");
        host.answer(500, "");
        host.answer(200, "image");
        assert_eq!(run(&host), "2 games");
        let notices = [
            "romm library updated (+0 / -1)",
            "romm media downloaded (1)",
            "saves",
        ];
        assert_eq!(FakeHost::taken(&host.notices), notices);
        let lines = FakeHost::taken(&host.lines);
        assert!(
            lines
                .iter()
                .any(|line| line.ends_with("limit 2048 MB, 1 evicted, 1 to download")),
            "{lines:?}"
        );
        assert!(!folder.join("library/nes.xml").exists());
        assert!(read("collections.xml").contains("Best"), "it is kept");
        fs::remove_dir_all(&host.folder).unwrap();
    }

    /// The server says three times that it cannot tell its medias: it is not asked any more.
    #[test]
    fn medias_that_the_server_cannot_tell() {
        let _lock = test_lock();
        let host = paired("library-medias");
        host.answer(200, PLATFORMS);
        host.answer(404, "");
        for id in 1..=5 {
            host.answer(200, &page(&[game(id, &id.to_string())], 5));
            if id <= 3 {
                host.answer(500, "busy");
            }
        }
        for status in [404, 404, 404] {
            host.answer(status, "");
        }
        for _ in 1..=5 {
            host.answer(200, "image");
        }
        assert_eq!(run(&host), "5 games");
        let asked = host.asked().into_iter();
        let asked = asked.filter(|path| path.starts_with("/api/roms/media"));
        assert_eq!(asked.count(), 3);
        let line =
            "Warning RomM: /api/roms/media failing (busy), media taken as recorded for this sync";
        let lines = FakeHost::taken(&host.lines);
        assert_eq!(lines.iter().filter(|found| *found == line).count(), 1);
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn what_stops_it() {
        let _lock = test_lock();
        let host = paired("library-stops");
        for (answers, status) in [
            (
                &[(401, "")][..],
                "authorization rejected, pair this device again",
            ),
            (&[(200, "{")], "invalid server response"),
            (&[(200, "{}")], "invalid server response"),
            (
                &[(200, r#"[{"id":1,"slug":"strange"}]"#), (200, "[]")],
                "no matching emulationstation system",
            ),
            (&[(500, "a"); 6], "server unreachable (a)"),
            (
                &[
                    (200, PLATFORMS),
                    (404, ""),
                    (500, "b"),
                    (500, "b"),
                    (500, "b"),
                ],
                "sync failed (b)",
            ),
            (
                &[(200, PLATFORMS), (404, ""), (200, r#"{"items":{}}"#)],
                "sync failed (invalid server response)",
            ),
        ] {
            for (status, body) in answers {
                host.answer(*status, body);
            }
            assert_eq!(run(&host), status);
            host.asked();
        }
        assert_eq!(FakeHost::taken(&host.notices), [""; 0]);

        begin();
        host.answer(200, "[]");
        host.answer(404, "");
        assert_eq!(run(&host), "no emulationstation system configured");

        let state = State::default();
        state.is_cancelled.store(true, SeqCst);
        host.answer(200, "[]");
        synchronize(&host, &state);
        assert_eq!(*lock(&state.status), b"synchronization cancelled");

        fs::remove_file(host.folder.join("credentials.json")).unwrap();
        assert_eq!(run(&host), "not configured");
        fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn a_file_that_cannot_be_written() {
        let _lock = test_lock();
        let host = paired("library-full");
        let cache = host.cache_folder();
        let _ = Changer { cache: None }.create_folder(&host.folder());
        fs::write(to_path(&cache), "a file").unwrap();
        host.answer(200, PLATFORMS);
        host.answer(404, "");
        host.answer(200, &page(&[game(1, "Far")], 1));
        host.answer(404, "");
        assert_eq!(run(&host), "unable to write the library snapshot");
        fs::remove_dir_all(&host.folder).unwrap();
    }
}
