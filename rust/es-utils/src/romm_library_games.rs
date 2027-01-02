//! The games of the library, page after page.

use crate::json::Json;
use crate::json_view::View;
use crate::romm;
use crate::romm_catalog::{Part, Record};
use crate::romm_download::{library_page_request, stored_media_request};
use crate::romm_library::{Run, System, SYNCHRONIZING};
use crate::romm_record::{self, Hidden};
use crate::romm_server::{Level, Query};
use crate::romm_stored_media;
use crate::romm_sync_run::{is_last_page, Games};
use crate::romm_work;
use crate::text::until_zero;
use std::collections::{BTreeMap, HashMap};
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering::SeqCst};
use std::sync::{Mutex, PoisonError};

const PAGE: usize = 500;
/// The games of a request about their medias
const MEDIA_PAGE: usize = 100;

/// The sizes of the medias that the server has, by their paths
type Sizes = HashMap<Vec<u8>, i64>;

/// Asks the server which medias it really has: it can record some that are not there. Only the last versions tell it.
struct StoredMedias {
    is_known: AtomicBool,
    failures: AtomicUsize,
}

impl StoredMedias {
    /// The medias of each game, or nothing if the server does not say it. A game that has none can be left out.
    fn read(&self, run: &Run, page: View) -> Option<HashMap<i32, Sizes>> {
        if !self.is_known.load(SeqCst) {
            return None;
        }
        let ids: Vec<i32> = page
            .items()
            .map(romm_record::id)
            .filter(|id| *id > 0)
            .collect();
        let mut stored: HashMap<i32, Sizes> = HashMap::new();
        for ids in ids.chunks(MEDIA_PAGE) {
            let query = Query {
                path: &stored_media_request(ids),
                is_quiet: true,
                ..Query::default()
            };
            let reply = run.client.ask(&query, run.cancel(), None);
            if !reply.is_ok() {
                if matches!(reply.status, 404 | 405 | 422) {
                    if self.is_known.swap(false, SeqCst) {
                        let line = "RomM: server without /api/roms/media, media taken as recorded";
                        run.log(Level::Info, line);
                    }
                } else if !reply.is_cancelled
                    && self.failures.fetch_add(1, SeqCst) >= 2
                    && self.is_known.swap(false, SeqCst)
                {
                    let start = b"RomM: /api/roms/media failing (";
                    let end = b"), media taken as recorded for this sync";
                    let line = [&start[..], &reply.detail(), end].concat();
                    run.host.log(Level::Warning, &line);
                }
                return None;
            }
            let answer = Json::parse(&reply.body).ok()?;
            let items = View::root(&answer).get("items");
            if !items.is_array() {
                return None;
            }
            for (game, path, size) in romm_stored_media::read(items) {
                stored.entry(game).or_default().insert(path, size);
            }
        }
        (!run.is_cancelled()).then_some(stored)
    }
}

/// A game as the cache keeps it, if ES can show it.
fn record(
    run: &Run,
    rom: View,
    systems: &BTreeMap<i32, System>,
    stored: Option<&Sizes>,
) -> Option<Record> {
    let platform = rom.get("platform_id").whole();
    let platform = platform.and_then(|id| i32::try_from(id).ok())?;
    let system = systems.get(&platform)?;
    let extensions: Vec<&[u8]> = system.extensions.iter().map(Vec::as_slice).collect();
    let target = romm_record::System {
        name: &system.name,
        extensions: &extensions,
        has_packages: run.host.has_packages(),
    };
    let size = |path: &[u8]| stored.and_then(|sizes| sizes.get(path)).copied();
    let found = match romm_record::read(rom, &target, stored.is_some().then_some(&size)) {
        Ok(found) => found,
        Err(Hidden::Missing) => return None,
        Err(Hidden::Unsupported) => {
            let (name, system) = (rom.field("fs_name"), &system.name[..]);
            let end = b"): multi-file game this system cannot show, skipped";
            let line = [b"RomM: ", name, b" (", system, end].concat();
            run.host.log(Level::Info, &line);
            return None;
        }
    };
    let part = |part: romm_record::Part| Part {
        id: part.id,
        path: part.path,
        size: part.size,
        rom_id: 0,
    };
    let mut game = Record {
        rom_id: found.game,
        platform_id: platform,
        file_id: found.file,
        size: found.size,
        system: system.name.clone(),
        file_name: found.file_name,
        updated_at: until_zero(rom.field("updated_at")).to_vec(),
        kind: found.kind.into(),
        folder_name: found.folder_name,
        parts: found.parts.into_iter().map(part).collect(),
        discs: found.discs,
        cheevos_id: found.achievements,
        cheevos_hash: found.achievements_hash,
        name: found.name,
        desc: found.description,
        release_date: found.release_date,
        developer: found.developer,
        publisher: found.publisher,
        genre: found.genre,
        players: found.players,
        rating: found.rating,
        ..Record::default()
    };
    for (place, media) in found.medias.into_iter().enumerate() {
        game.media_url[place] = media.url;
        game.media_file[place] = media.file;
        game.media_size[place] = media.size;
    }
    Some(game)
}

/// What the threads found
struct Found {
    games: Games,
    /// When the last change was made on the server, or -1
    newest: i64,
    error: Option<Vec<u8>>,
}

struct Fetch<'a> {
    run: &'a Run<'a>,
    systems: &'a BTreeMap<i32, System>,
    medias: StoredMedias,
    received: AtomicUsize,
    has_failed: AtomicBool,
    found: Mutex<Found>,
}

impl Fetch<'_> {
    fn is_stopped(&self) -> bool {
        self.run.is_cancelled() || self.has_failed.load(SeqCst)
    }

    fn change(&self, change: impl FnOnce(&mut Found)) {
        change(&mut self.found.lock().unwrap_or_else(PoisonError::into_inner));
    }

    /// All the pages of a platform
    fn platform(&self, platform: i32) -> Result<(), Vec<u8>> {
        let run = self.run;
        let mut offset = 0i32;
        loop {
            romm_work::wait_for_game(run.host, &|| self.is_stopped());
            if self.is_stopped() {
                return Ok(());
            }
            let reply = run.ask(&library_page_request(platform, PAGE as i32, offset), 3);
            if run.is_cancelled() {
                return Ok(());
            }
            if !reply.is_ok() {
                return Err(reply.detail());
            }
            let page = Json::parse(&reply.body).ok();
            let page = page.as_ref().map(View::root);
            let page = page.filter(|page| page.get("items").is_array());
            let page = page.ok_or(&b"invalid server response"[..])?;
            let items = page.get("items");

            let stored = self.medias.read(run, items);
            let nothing = Sizes::new();
            let (mut games, mut newest) = (Vec::new(), -1);
            for rom in items.items() {
                let sizes = stored.as_ref();
                let sizes = sizes.map(|sizes| sizes.get(&romm_record::id(rom)).unwrap_or(&nothing));
                let updated = romm::seconds(until_zero(rom.field("updated_at")));
                newest = newest.max(updated.unwrap_or(-1));
                games.extend(record(run, rom, self.systems, sizes));
            }
            self.change(|found| {
                let games = games.into_iter().map(|game| (game.rom_id, game));
                found.games.extend(games);
                found.newest = found.newest.max(newest);
            });

            let count = items.items().len();
            let received = self.received.fetch_add(count, SeqCst) + count;
            run.tell(SYNCHRONIZING, &received.to_string());
            offset = offset.saturating_add(count.try_into().unwrap_or(i32::MAX));
            if is_last_page(count, page.get("total").whole(), offset, PAGE) {
                return Ok(());
            }
        }
    }
}

/// The games of the platforms that ES can show, and when the last change was made on the server. Each thread has its
/// platform. An error stops them all: half of a library would remove the other games.
pub(crate) fn fetch(
    run: &Run,
    systems: &BTreeMap<i32, System>,
    platforms: &[i32],
) -> Result<(Games, i64), Vec<u8>> {
    let fetch = Fetch {
        run,
        systems,
        medias: StoredMedias {
            is_known: AtomicBool::new(true),
            failures: AtomicUsize::new(0),
        },
        received: AtomicUsize::new(0),
        has_failed: AtomicBool::new(false),
        found: Mutex::new(Found {
            games: Games::new(),
            newest: -1,
            error: None,
        }),
    };
    let is_stopped = || fetch.is_stopped();
    let workers = romm_work::workers();
    romm_work::run(run.host, platforms.len(), workers, &is_stopped, &|place| {
        if let Err(error) = fetch.platform(platforms[place]) {
            fetch.change(|found| found.error = Some(error));
            fetch.has_failed.store(true, SeqCst);
        }
    });
    let found = fetch.found.into_inner();
    let found = found.unwrap_or_else(PoisonError::into_inner);
    match found.error {
        Some(error) => Err(error),
        None => Ok((found.games, found.newest)),
    }
}
