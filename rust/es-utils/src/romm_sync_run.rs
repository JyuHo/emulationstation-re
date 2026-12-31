//! What one synchronization of the library of a `RomM` server compares and chooses: the changes since the previous
//! snapshot, the cached medias to drop, the games whose medias the cache may hold, and the pages to read.

use crate::case;
use crate::os::OsStrExt;
use crate::path;
use crate::romm_collections;
use crate::romm_medias::COUNT;
use std::collections::{BTreeSet, HashMap, HashSet};
use std::ffi::OsStr;
use std::path::Path;

/// A game of a snapshot, as the comparison sees it.
#[derive(Clone, Copy)]
pub struct SnapshotRecord<'a> {
    pub rom_id: i32,
    pub system: &'a [u8],
    pub file_name: &'a [u8],
    pub in_playlist: i32,
    pub media_url: &'a [&'a [u8]],
    pub media_files: &'a [&'a [u8]],
}

impl SnapshotRecord<'_> {
    fn media_at(&self, index: usize) -> (&[u8], &[u8]) {
        let url = self.media_url.get(index).copied().unwrap_or_default();
        let file = self.media_files.get(index).copied().unwrap_or_default();
        (url, file)
    }
}

/// Whether the media of two versions of a record differ (URL or cached file name).
pub fn media_changed(a: &SnapshotRecord, b: &SnapshotRecord) -> bool {
    for index in 0..COUNT {
        if a.media_at(index) != b.media_at(index) {
            return true;
        }
    }
    false
}

/// What changed since the previous snapshot.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Changes {
    pub added: i32,
    pub removed: i32,
    pub media_changed: bool,
    pub changed: bool,
    /// 0 none, 1 the library, 2 the collections
    pub notify: u8,
}

/// The games gained or lost and the media changed between the previous snapshots and the new ones.
pub fn changes(
    previous: &[SnapshotRecord],
    records: &[SnapshotRecord],
    collections_changed: bool,
) -> Changes {
    let old: HashMap<i32, &SnapshotRecord> = previous
        .iter()
        .map(|record| (record.rom_id, record))
        .collect();
    let mut added = 0;
    let mut removed = 0;
    let mut media_changed_flag = false;
    for record in records {
        match old.get(&record.rom_id) {
            None => added += 1,
            Some(previous) => {
                if media_changed(previous, record) {
                    media_changed_flag = true;
                }
            }
        }
    }
    let current: HashSet<i32> = records.iter().map(|record| record.rom_id).collect();
    for record in previous {
        if !current.contains(&record.rom_id) {
            removed += 1;
        }
    }
    let changed = added > 0 || removed > 0 || media_changed_flag || collections_changed;
    let notify = if changed && added + removed > 0 {
        1
    } else if collections_changed {
        2
    } else {
        0
    };
    Changes {
        added,
        removed,
        media_changed: media_changed_flag,
        changed,
        notify,
    }
}

/// The cached medias whose URL changed on the server, to drop before downloading them again.
pub fn stale_media_paths(
    previous: &[SnapshotRecord],
    records: &[SnapshotRecord],
    directories: &[&[u8]],
    is_directory: impl Fn(&[u8]) -> bool,
) -> Vec<Vec<u8>> {
    let old: HashMap<i32, &SnapshotRecord> = previous
        .iter()
        .map(|record| (record.rom_id, record))
        .collect();
    let mut stale = Vec::new();
    for index in 0..COUNT {
        let directory = directories.get(index).copied().unwrap_or_default();
        if !is_directory(directory) {
            continue;
        }
        for record in records {
            let Some(previous) = old.get(&record.rom_id) else {
                continue;
            };
            let (url, file) = record.media_at(index);
            if !file.is_empty() && previous.media_at(index).0 != url {
                stale.push([directory, b"/", file].concat());
            }
        }
    }
    stale
}

/// The games whose medias the cache may hold, and the games pinned by the favorites or the chosen collections.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Candidates {
    pub games: Vec<i32>,
    pub pinned: Vec<i32>,
}

/// `system_path` gives the folder of an ES system (empty if unknown), `exists` tells whether a file is on the device.
/// `collections_keys` are the keys of the collections chosen in the settings, `snapshot` the collections of the server.
pub fn candidates(
    records: &[SnapshotRecord],
    hidden_systems: &[&[u8]],
    collections_keys: &[&[u8]],
    snapshot: &[u8],
    system_path: impl Fn(&[u8]) -> Vec<u8>,
    exists: impl Fn(&[u8]) -> bool,
) -> Candidates {
    let mut rom_of: HashMap<(Vec<u8>, Vec<u8>), i32> = HashMap::new();
    for record in records {
        rom_of.insert(
            (record.system.to_vec(), record.file_name.to_vec()),
            record.rom_id,
        );
    }

    let mut games = Vec::new();
    for record in records {
        if hidden_systems.contains(&record.system) || record.in_playlist > 0 {
            continue;
        }
        let system_path = system_path(record.system);
        if !system_path.is_empty()
            && exists(&[system_path.as_slice(), b"/", record.file_name].concat())
        {
            continue;
        }
        games.push(record.rom_id);
    }

    let mut pinned = BTreeSet::new();
    if let Some(collections) =
        romm_collections::read_snapshot_file(Path::new(OsStr::from_bytes(snapshot)))
    {
        for collection in collections {
            let chosen = collections_keys.contains(&collection.key.as_slice());
            if !collection.favorite && !chosen {
                continue;
            }
            for (system, file) in collection.games {
                if let Some(rom) = rom_of.get(&(system, file)) {
                    pinned.insert(*rom);
                }
            }
        }
    }

    Candidates {
        games,
        pinned: pinned.into_iter().collect(),
    }
}

/// The XML snapshot files to remove because no new snapshot was written for their system.
pub fn stale_snapshot_files(files: &[&[u8]], written: &[&[u8]]) -> Vec<Vec<u8>> {
    files
        .iter()
        .filter(|file| case::lower(path::extension(file, true)) == b".xml")
        .filter(|file| !written.contains(&path::stem(file)))
        .map(|file| file.to_vec())
        .collect()
}

/// Whether a request that failed may be retried (a refused token or a cancellation stops).
pub fn can_retry(ok: bool, cancelled: bool, unauthorized: bool) -> bool {
    !ok && !cancelled && !unauthorized
}

/// Whether a page is the last one: a short page, or the offset reached the total.
pub fn page_finished(count: i32, total: i64, offset: i32, page_size: i32) -> bool {
    count == 0
        || if total >= 0 {
            i64::from(offset) >= total
        } else {
            count < page_size
        }
}

/// Why a request to `/api/roms/media` failed: 0 it did not fail, 1 the server has no such route, 2 a failure.
pub fn stored_media_failure(status: i32, cancelled: bool) -> u8 {
    if (200..=299).contains(&status) {
        0
    } else if matches!(status, 404 | 405 | 422) {
        1
    } else if cancelled {
        0
    } else {
        2
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    fn record<'a>(
        id: i32,
        system: &'a [u8],
        file: &'a [u8],
        in_playlist: i32,
        urls: &'a [&'a [u8]],
        files: &'a [&'a [u8]],
    ) -> SnapshotRecord<'a> {
        SnapshotRecord {
            rom_id: id,
            system,
            file_name: file,
            in_playlist,
            media_url: urls,
            media_files: files,
        }
    }

    #[test]
    fn compares_snapshots() {
        let urls_a = [&b"/a.png"[..]];
        let files_a = [&b"1.png"[..]];
        let urls_b = [&b"/b.png"[..]];
        let files_b = [&b"1.png"[..]];
        let a = record(1, b"snes", b"a.sfc", 0, &urls_a, &files_a);
        let b = record(2, b"snes", b"b.sfc", 0, &urls_a, &files_a);
        let c = record(1, b"snes", b"a.sfc", 0, &urls_b, &files_b);
        assert!(!media_changed(&a, &a));
        assert!(media_changed(&a, &c));

        let change = changes(&[a, b], &[c], false);
        assert_eq!(change.added, 0);
        assert_eq!(change.removed, 1);
        assert!(change.media_changed && change.changed);
        assert_eq!(change.notify, 1);

        let added = changes(&[], &[a], false);
        assert_eq!((added.added, added.removed), (1, 0));
        assert_eq!(added.notify, 1);
        let collections = changes(&[a], &[a], true);
        assert_eq!(
            (collections.added, collections.removed, collections.notify),
            (0, 0, 2)
        );
        let same = changes(&[a], &[a], false);
        assert!(!same.changed);
        assert_eq!(same.notify, 0);
    }

    #[test]
    fn finds_stale_medias_and_candidates() {
        let root = std::env::temp_dir().join(format!("es-sync-run-{}", std::process::id()));
        let _ = fs::remove_dir_all(&root);
        fs::create_dir_all(root.join("covers")).unwrap();
        fs::create_dir_all(root.join("roms/snes")).unwrap();
        fs::write(root.join("roms/snes/local.sfc"), b"").unwrap();
        let root_text = root.to_string_lossy().replace('\\', "/");
        let covers = format!("{root_text}/covers").into_bytes();
        let snapshot = format!("{root_text}/collections.xml");
        fs::write(
            &snapshot,
            br#"<rommCollections version="1"><collection key="c1" favorite="true" name="F"><game system="snes" file="remote.sfc"/><game system="snes" file="local.sfc"/></collection><collection key="c2" name="G"><game system="nes" file="x.nes"/></collection><collection key="c3" name="H"><game system="snes" file="remote.sfc"/></collection></rommCollections>"#,
        )
        .unwrap();

        let urls_a = vec![&b"/assets/a.png"[..]; COUNT];
        let files_a = vec![&b"1.png"[..]; COUNT];
        let mut urls_b = urls_a.clone();
        urls_b[0] = b"/assets/b.png";
        let mut files_b = files_a.clone();
        files_b[5] = b"2.mp4";
        let old = record(7, b"snes", b"remote.sfc", 0, &urls_a, &files_a);
        let new = record(7, b"snes", b"remote.sfc", 0, &urls_b, &files_b);
        let local = record(8, b"snes", b"local.sfc", 0, &urls_a, &files_a);
        let hidden = record(9, b"hide", b"x.sfc", 0, &urls_a, &files_a);
        let disc = record(10, b"snes", b"disc.cue", 1, &urls_a, &files_a);
        let records = [new, local, hidden, disc];
        let dirs = [&covers[..]];
        let stale = stale_media_paths(&[old], &records, &dirs, |directory| {
            directory == covers.as_slice()
        });
        assert!(stale.contains(&format!("{root_text}/covers/1.png").into_bytes()));
        assert!(!stale.iter().any(|path| path.ends_with(b"2.mp4")));

        let keys = [&b"c3"[..]];
        let hidden_systems = [&b"hide"[..]];
        let system_path = |system: &[u8]| {
            if system == b"snes" {
                format!("{root_text}/roms/snes").into_bytes()
            } else {
                Vec::new()
            }
        };
        let exists = |path: &[u8]| path == format!("{root_text}/roms/snes/local.sfc").as_bytes();
        let candidates = candidates(
            &records,
            &hidden_systems,
            &keys,
            snapshot.as_bytes(),
            system_path,
            exists,
        );
        assert_eq!(candidates.games, [7]);
        assert_eq!(candidates.pinned, [7, 8]);
        fs::remove_dir_all(&root).unwrap();
    }

    #[test]
    fn snapshots_and_pages() {
        let files = [
            &b"/lib/snes.xml"[..],
            b"/lib/nes.XML",
            b"/lib/readme.txt",
            b"/lib/empty.xml",
        ];
        let written = [&b"snes"[..]];
        let stale = stale_snapshot_files(&files, &written);
        assert_eq!(
            stale,
            [b"/lib/nes.XML".to_vec(), b"/lib/empty.xml".to_vec()]
        );
        assert!(can_retry(false, false, false));
        assert!(!can_retry(true, false, false));
        assert!(!can_retry(false, true, false));
        assert!(!can_retry(false, false, true));
        assert!(page_finished(0, 100, 0, 500));
        assert!(page_finished(10, 10, 10, 500));
        assert!(!page_finished(10, 11, 10, 500));
        assert!(page_finished(10, -1, 10, 500));
        assert!(!page_finished(500, -1, 500, 500));
        assert_eq!(stored_media_failure(200, false), 0);
        assert_eq!(stored_media_failure(404, false), 1);
        assert_eq!(stored_media_failure(422, false), 1);
        assert_eq!(stored_media_failure(500, true), 0);
        assert_eq!(stored_media_failure(500, false), 2);
    }
}
