//! The medias of the game that the player looks at, when the synchronization did not download them: another thread does,
//! then the lists show them.

use crate::disk::{state, to_path};
use crate::romm;
use crate::romm_account::Config;
use crate::romm_catalog_state::{get_remote_game, get_rom_id, is_active, RemoteGame};
use crate::romm_config::image_media;
use crate::romm_download::media_path;
use crate::romm_media_cache::tier;
use crate::romm_medias::MEDIAS;
use crate::romm_server::{Host, Level, Query};
use crate::romm_viewed;
use std::cmp::Reverse;
use std::collections::VecDeque;
use std::sync::atomic::{AtomicBool, Ordering::SeqCst};
use std::sync::{Condvar, Mutex, MutexGuard, PoisonError};
use std::thread::{self, JoinHandle};

/// The oldest requests are forgotten
const MOST_REQUESTS: usize = 50;

/// A game whose medias are missing
struct Request {
    path: Vec<u8>,
    game: RemoteGame,
    /// The ones that matter most come first
    medias: Vec<usize>,
}

/// What the lists and the thread share
#[derive(Default)]
struct Demand {
    /// Empty when the player does not use `RomM`
    server: Vec<u8>,
    folder: Vec<u8>,
    /// The ones that the player wants from the library. The ones that matter most come first
    medias: Vec<usize>,
    /// The one that the lists show, if the player chose it
    image: Option<usize>,
    /// The last game that was looked at is the first one
    queue: VecDeque<Request>,
    thread: Option<JoinHandle<()>>,
}

static DEMAND: Mutex<Option<Demand>> = Mutex::new(None);
static WAKE: Condvar = Condvar::new();
static IS_STOPPED: AtomicBool = AtomicBool::new(false);

fn lock() -> MutexGuard<'static, Option<Demand>> {
    DEMAND.lock().unwrap_or_else(PoisonError::into_inner)
}

/// Follows the settings, each time that the lists are loaded.
pub fn configure(host: &dyn Host, config: &Config) {
    let image = image_media(&config.image).map(|media| media as usize);
    let mut medias = config.library_medias();
    medias.sort_by_key(|media| Reverse(tier(*media as i32, image.map(|image| image as i32))));
    let server = if config.is_usable() {
        romm::server(&config.url)
    } else {
        Vec::new()
    };
    let folder = config.cache_folder(host);
    if !server.is_empty() {
        romm_viewed::load(&[&folder[..], b"/viewed.txt"].concat());
    }
    let mut demand = lock();
    let demand = demand.get_or_insert_default();
    demand.server = server;
    demand.folder = folder;
    demand.medias = medias;
    demand.image = image;
}

fn file(folder: &[u8], game: &RemoteGame, media: usize) -> Vec<u8> {
    let name = &game.media_file[media];
    [folder, b"/", MEDIAS[media].folder.as_bytes(), b"/", name].concat()
}

/// A list stopped on a game. `is_remote`: it is not on this device. `when`: in seconds since 1970.
pub fn show(host: &'static dyn Host, path: &[u8], is_remote: bool, when: i64) {
    if !is_active() {
        return;
    }
    let number = get_rom_id(path);
    if number > 0 {
        romm_viewed::note(number, when);
    }
    let Some(game) = get_remote_game(path).filter(|_| is_remote) else {
        return;
    };

    let mut demand = lock();
    let Some(demand) = demand.as_mut().filter(|demand| !demand.server.is_empty()) else {
        return;
    };
    let is_missing = |media: &usize| {
        !game.media_file[*media].is_empty() && !state(&file(&demand.folder, &game, *media)).exists
    };
    let medias: Vec<usize> = demand.medias.iter().copied().filter(is_missing).collect();
    if medias.is_empty() {
        return;
    }
    let start = format!("RomM: media on demand: {} type(s) for ", medias.len());
    host.log(Level::Debug, &[start.as_bytes(), path].concat());

    demand.queue.retain(|request| request.path != path);
    demand.queue.push_front(Request {
        path: path.to_vec(),
        game,
        medias,
    });
    demand.queue.truncate(MOST_REQUESTS);
    if demand.thread.is_none() {
        IS_STOPPED.store(false, SeqCst);
        demand.thread = Some(thread::spawn(move || work(host)));
    }
    WAKE.notify_one();
}

/// At the end of ES: waits for the thread, and keeps when the games were looked at.
pub fn stop() {
    let thread = {
        let mut demand = lock();
        IS_STOPPED.store(true, SeqCst);
        demand.as_mut().and_then(|demand| {
            demand.queue.clear();
            demand.thread.take()
        })
    };
    WAKE.notify_all();
    if let Some(thread) = thread {
        let _ = thread.join();
    }
    IS_STOPPED.store(false, SeqCst);
    romm_viewed::save();
}

/// The next request, with the server that it is for. Nothing when the thread must end.
fn next() -> Option<(Request, Vec<u8>, Option<usize>)> {
    let mut demand = lock();
    loop {
        if IS_STOPPED.load(SeqCst) {
            return None;
        }
        if let Some(demand) = demand.as_mut() {
            if let Some(request) = demand.queue.pop_front() {
                return Some((request, demand.server.clone(), demand.image));
            }
        }
        demand = WAKE.wait(demand).unwrap_or_else(PoisonError::into_inner);
    }
}

fn work(host: &dyn Host) {
    host.lower_priority();
    while let Some((request, server, image)) = next() {
        let config = Config::load(host);
        // The player can have changed the server since
        if config.is_usable() && romm::server(&config.url) == server {
            fetch(host, &config, &request, image);
        }
    }
}

fn fetch(host: &dyn Host, config: &Config, request: &Request, image: Option<usize>) {
    let client = config.client(host);
    let folder = config.cache_folder(host);
    for media in request.medias.iter().copied() {
        if IS_STOPPED.load(SeqCst) {
            return;
        }
        let file = file(&folder, &request.game, media);
        if state(&file).exists {
            continue;
        }
        let _ = host.disk().create_folder(crate::path::parent(&file));
        let query = Query {
            path: &media_path(&request.game.media_url[media]),
            file: &file,
            ..Query::default()
        };
        let reply = client.ask(&query, Some(&IS_STOPPED), None);
        // The synchronization can have downloaded it at the same time
        if reply.is_ok() || to_path(&file).exists() {
            host.show_media(&request.path, media, &file, image);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::romm_catalog_state::{prepare, register_remote, set_known, test_lock};
    use crate::romm_library_medias::cache_use;
    use crate::romm_server::fake::FakeHost;
    use std::time::Duration;

    const GAME: &[u8] = b"/roms/snes/Game.sfc";

    /// A server with a game, whose cover, manual and wheel are known
    fn ready(name: &str, settings: &[(&'static str, &'static str)]) -> (&'static FakeHost, String) {
        let host: &FakeHost = Box::leak(Box::new(FakeHost::paired(name, settings)));
        let folder = String::from_utf8(Config::load(host).cache_folder(host)).unwrap();
        let folder = folder.replace(&format!("{}/", host.text_folder()), "");
        host.write(&format!("{folder}/library/snes.xml"), "<rommLibrary/>");
        host.write(&format!("{folder}/viewed.txt"), "5 100\n");
        prepare(host, &[]);
        let mut game = RemoteGame::default();
        for (media, name) in [(0, "1.png"), (1, "1.pdf"), (11, "1.jpg")] {
            game.media_url[media] = format!("/assets/{name}").into();
            game.media_file[media] = name.into();
        }
        register_remote(GAME, game.clone());
        set_known(GAME, game, 7);
        (host, folder)
    }

    fn wait(host: &FakeHost, count: usize) -> Vec<String> {
        for _ in 0..500 {
            if host.notices.lock().unwrap().len() >= count {
                break;
            }
            thread::sleep(Duration::from_millis(10));
        }
        stop();
        FakeHost::taken(&host.notices)
    }

    #[test]
    fn downloads_what_is_missing() {
        let _guard = test_lock();
        let settings = [
            ("romm.sync.cover", "1"),
            ("romm.sync.manual", "1"),
            ("romm.image", "wheel"),
        ];
        let (host, folder) = ready("romm-demand", &settings);
        let cached = |media: usize, name: &str| format!("{folder}/{}/{name}", MEDIAS[media].folder);
        host.write(&cached(1, "1.pdf"), "manual");
        host.answer(404, "");
        host.answer(200, "wheel");
        show(host, GAME, true, 1000);
        let shown = wait(host, 1);
        // what the server does not have is not shown
        assert_eq!(
            shown,
            [format!(
                "/roms/snes/Game.sfc 11 /{} Some(11)",
                cached(11, "1.jpg")
            )]
        );
        let viewed = crate::files::read_text(to_path(&host.path(&format!("{folder}/viewed.txt"))));
        assert_eq!(viewed, b"5 100\n7 1000\n");
        assert_eq!(cache_use(host).0, 11);

        // A game of this device, a game that is not of the server
        show(host, GAME, false, 2000);
        show(host, b"/roms/snes/Other.sfc", true, 3000);
        assert!(lock().as_ref().unwrap().thread.is_none());
        assert_eq!(romm_viewed::last(7), 2000);
        std::fs::remove_dir_all(&host.folder).unwrap();
    }

    #[test]
    fn last_games_come_first() {
        let _guard = test_lock();
        let (host, _) = ready("romm-demand-queue", &[("romm.sync.cover", "1")]);
        // this thread already ended: nothing takes the requests
        lock().as_mut().unwrap().thread = Some(thread::spawn(|| {}));
        let game = get_remote_game(GAME).unwrap();
        let path = |number: usize| format!("/roms/{number}").into_bytes();
        for number in 0..60 {
            register_remote(&path(number), game.clone());
            show(host, &path(number), true, 1);
        }
        show(host, &path(30), true, 1);
        let queue = || -> Vec<Vec<u8>> {
            let demand = lock();
            let queue = demand.as_ref().unwrap().queue.iter();
            queue.map(|request| request.path.clone()).collect()
        };
        let all = queue();
        assert_eq!(all.len(), MOST_REQUESTS);
        assert_eq!(all[..3], [path(30), path(59), path(58)]);
        assert_eq!(all.iter().filter(|other| **other == path(30)).count(), 1);
        assert_eq!(all[49], path(10));
        stop();
        assert!(queue().is_empty());

        // The player changed the server: the games of the old one are not asked to it
        lock().as_mut().unwrap().server = b"http://other".to_vec();
        show(host, GAME, true, 1);
        thread::sleep(Duration::from_millis(50));
        stop();
        assert!(host.requests.lock().unwrap().is_empty());

        // No server
        lock().as_mut().unwrap().server.clear();
        show(host, GAME, true, 1);
        assert!(queue().is_empty());
        std::fs::remove_dir_all(&host.folder).unwrap();
    }
}
