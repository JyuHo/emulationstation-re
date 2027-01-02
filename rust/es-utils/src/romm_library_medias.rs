//! The medias of the games that are on the server and not on this device. What fits in the cache is downloaded: the lists
//! show them the next time they are loaded.

use crate::disk::{state, to_path};
use crate::romm_account::Config;
use crate::romm_catalog::Record;
use crate::romm_catalog_state::system_path;
use crate::romm_collections::read_snapshot_file;
use crate::romm_config::image_media;
use crate::romm_download::media_path;
use crate::romm_library::{files, Run};
use crate::romm_media_cache::{limit, plan, Cached, Media, Plan};
use crate::romm_media_worker::{
    sync_media_failures_stop, sync_media_progress, sync_media_start, SyncStart, FAILURE_LIMIT,
};
use crate::romm_medias::MEDIAS;
use crate::romm_server::{Host, Level, Query};
use crate::romm_sync_run::{candidates, pinned, stale_medias, Games};
use crate::romm_viewed;
use crate::romm_work;
use crate::settings_page::{tr, Label};
use std::collections::BTreeSet;
use std::fs;
use std::sync::atomic::{AtomicBool, AtomicI32, AtomicU64, Ordering::SeqCst};

const DOWNLOADING: Label = tr("DOWNLOADING MEDIA");
const DOWNLOADED: Label = tr("ROMM MEDIA DOWNLOADED");

/// A media to download
#[derive(Clone, Copy)]
struct Job<'a> {
    game: &'a Record,
    media: usize,
}

fn folder(run: &Run, media: usize) -> Vec<u8> {
    run.path(MEDIAS[media].folder)
}

fn size(file: &[u8]) -> u64 {
    fs::metadata(to_path(file)).map_or(0, |file| file.len())
}

/// The bytes of the medias that are kept for the server, and how many there can be.
pub fn cache_use(host: &dyn Host) -> (u64, u64) {
    let config = Config::load(host);
    let server = config.cache_folder(host);
    let folders = MEDIAS
        .iter()
        .map(|media| [&server[..], b"/", media.folder.as_bytes()].concat());
    let used = folders
        .flat_map(|folder| files(&folder))
        .map(|file| size(&file))
        .sum();
    let cache = host.cache_folder();
    let _ = host.disk().create_folder(&cache);
    (used, limit(&config.cache_size, host.space(&cache), used))
}

/// Removes what has no place any more, and gives what to download: the medias that matter most come first.
fn choose<'a>(run: &Run, previous: &Games, games: &'a Games) -> (Vec<Job<'a>>, Plan) {
    let disk = run.host.disk();
    // A file that changed on the server has a new address, but the same name here
    for (media, file) in stale_medias(previous, games) {
        let _ = disk.remove(&[&folder(run, media)[..], b"/", file].concat());
    }

    let config = &run.config;
    let collections = read_snapshot_file(to_path(&run.path("collections.xml")));
    let pinned = pinned(games, &collections.unwrap_or_default(), &config.collections);
    let is_here = |game: &Record| {
        let folder = system_path(&game.system);
        !folder.is_empty() && state(&[&folder[..], b"/", &game.file_name].concat()).exists
    };
    romm_viewed::save();

    let wanted = config.library_medias();
    let (mut jobs, mut medias) = (Vec::new(), Vec::new());
    for game in candidates(games, &config.hidden_systems, is_here) {
        let viewed = romm_viewed::last(game.rom_id);
        for media in wanted.iter().copied() {
            let name = &game.media_file[media][..];
            if name.is_empty() {
                continue;
            }
            jobs.push(Job { game, media });
            medias.push(Media {
                name,
                kind: media as i32,
                game: game.rom_id,
                viewed,
                size: game.media_size[media],
                is_pinned: pinned.contains(&game.rom_id),
            });
        }
    }

    let files: Vec<(usize, Vec<u8>)> = (0..MEDIAS.len())
        .flat_map(|media| {
            let files = files(&folder(run, media)).into_iter();
            files.map(move |file| (media, file))
        })
        .collect();
    let cached: Vec<Cached> = files
        .iter()
        .map(|(media, file)| Cached {
            name: crate::path::file_name(file),
            kind: *media as i32,
            size: size(file),
        })
        .collect();
    let cache = run.host.cache_folder();
    let _ = disk.create_folder(&cache);
    let image = image_media(&config.image).map(|image| image as i32);
    let space = run.host.space(&cache);
    let plan = plan(&medias, &cached, image, &config.cache_size, space);

    for file in &plan.removals {
        let _ = disk.remove(&files[*file].1);
    }
    let chosen = plan.downloads.iter().map(|job| jobs[*job]).collect();
    (chosen, plan)
}

pub(crate) fn synchronize(run: &Run, previous: &Games, games: &Games) {
    if run.is_cancelled() {
        return;
    }
    let (jobs, plan) = choose(run, previous, games);
    let megabytes = |bytes: u64| bytes / (1024 * 1024);
    let limit = if plan.limit == u64::MAX {
        "none".into()
    } else {
        format!("{} MB", megabytes(plan.limit))
    };
    run.log(
        Level::Info,
        &format!(
            "RomM: media cache {} MB, limit {limit}, {} evicted, {} to download",
            megabytes(plan.usage),
            plan.removals.len(),
            jobs.len()
        ),
    );
    if !jobs.is_empty() && !run.is_cancelled() {
        download(run, &jobs, &plan);
    }
}

fn download(run: &Run, jobs: &[Job], plan: &Plan) {
    let workers = romm_work::workers();
    let count = jobs.len();
    run.log(
        Level::Info,
        &format!("RomM: {count} media files to download, {workers} in parallel"),
    );
    let folders: BTreeSet<usize> = jobs.iter().map(|job| job.media).collect();
    for media in folders {
        let _ = run.host.disk().create_folder(&folder(run, media));
    }

    let total = i32::try_from(count).unwrap_or(i32::MAX);
    let (started, fetched, failures) = (AtomicI32::new(0), AtomicI32::new(0), AtomicI32::new(0));
    let usage = AtomicU64::new(plan.usage);
    let is_failing = AtomicBool::new(false);
    let is_stopped = || run.is_cancelled() || is_failing.load(SeqCst);
    romm_work::run(run.host, count, workers, &is_stopped, &|place| {
        let Job { game, media } = jobs[place];
        // what is downloaded can be larger than the plan thought
        if sync_media_start(run.is_cancelled(), true, usage.load(SeqCst), plan.full)
            != SyncStart::Download
        {
            return;
        }
        let number = started.fetch_add(1, SeqCst) + 1;
        if sync_media_progress(number, total) {
            run.tell(DOWNLOADING, &format!("{number}/{total}"));
        }
        let file = [&folder(run, media)[..], b"/", &game.media_file[media]].concat();
        let query = Query {
            path: &media_path(&game.media_url[media]),
            file: &file,
            ..Query::default()
        };
        let reply = run.client.ask(&query, run.cancel(), None);
        if reply.is_ok() {
            fetched.fetch_add(1, SeqCst);
            usage.fetch_add(size(&file), SeqCst);
        } else if !reply.is_cancelled {
            let failed = failures.fetch_add(1, SeqCst) + 1;
            if sync_media_failures_stop(failed, fetched.load(SeqCst)) {
                let line = format!(
                    "RomM: media downloads stopped, {FAILURE_LIMIT} failures and none downloaded"
                );
                run.log(Level::Warning, &line);
                is_failing.store(true, SeqCst);
            }
        }
    });

    let fetched = fetched.into_inner();
    if fetched > 0 {
        let text = run.host.translate(DOWNLOADED.text);
        let count = format!(" ({fetched})");
        run.host.notify(&[&text[..], count.as_bytes()].concat());
    }
}
