//! Which medias of the `RomM` library stay on the disk: what a synchronization downloads, and what it removes to stay
//! under the size that the player chose.

use crate::numbers::integer;
use std::cmp::Reverse;
use std::collections::{HashMap, HashSet, VecDeque};

const KB: u64 = 1024;
const MB: u64 = 1024 * KB;
const GB: u64 = 1024 * MB;

/// How much a kind of media matters, and a rough size for the first downloads
struct Kind {
    tier: i32,
    size: u64,
}

const fn kind(tier: i32, size: u64) -> Kind {
    Kind { tier, size }
}

/// In the order of `Romm::Media` in C++
const KINDS: [Kind; 18] = [
    kind(6, 250 * KB), // cover
    kind(2, 8 * MB),   // manual
    kind(2, 3 * MB),   // walkthrough
    kind(5, 100 * KB), // marquee
    kind(3, 600 * KB), // bezel
    kind(1, 10 * MB),  // video
    kind(5, 250 * KB), // front of the box
    kind(4, 250 * KB), // back of the box
    kind(4, 500 * KB), // box in 3D
    kind(3, 600 * KB), // fan art
    kind(4, 250 * KB), // title screen
    kind(5, 100 * KB), // wheel
    kind(3, 500 * KB), // mix
    kind(4, 250 * KB), // cartridge
    kind(3, 500 * KB), // second mix
    kind(4, 250 * KB), // screenshot
    kind(4, 100 * KB), // side of the box
    kind(3, 600 * KB), // large cover
];

const OTHER: Kind = kind(3, 250 * KB);

fn kind_of(number: i32) -> &'static Kind {
    let kind = usize::try_from(number).ok();
    kind.and_then(|number| KINDS.get(number)).unwrap_or(&OTHER)
}

/// The higher, the more it matters. `image` is the kind that the lists show.
pub fn tier(kind: i32, image: Option<i32>) -> i32 {
    if image == Some(kind) {
        return KINDS[0].tier; // as a cover
    }
    kind_of(kind).tier
}

/// Where the medias are
#[derive(Clone, Copy)]
pub struct Disk {
    pub total: u64,
    pub available: u64,
}

/// What the medias can use. `setting` is `auto`, `unlimited` or a number of megabytes. Whatever it is, there is some
/// place left for the games: the smaller of 5 GB and a tenth of the disk.
pub fn limit(setting: &[u8], disk: Option<Disk>, usage: u64) -> u64 {
    let limit = match integer(setting, i64::MIN, i64::MAX) {
        _ if setting == b"unlimited" => u64::MAX,
        megabytes @ 1.. => megabytes.unsigned_abs().saturating_mul(MB),
        _ => disk.map_or(2 * GB, |disk| (disk.total / 10).min(10 * GB)),
    };
    let Some(disk) = disk else {
        return limit;
    };
    let kept_free = (disk.total / 10).min(5 * GB);
    limit.min(usage.saturating_add(disk.available.saturating_sub(kept_free)))
}

/// A media that the player wants
pub struct Media<'a> {
    /// The name of its file
    pub name: &'a [u8],
    pub kind: i32,
    pub game: i32,
    /// When the player saw the game for the last time, or 0
    pub viewed: i64,
    /// What the server says, or 0
    pub size: i64,
    /// Its game is in the favorites, or in a collection that the player chose
    pub is_pinned: bool,
}

/// A file that is there
pub struct Cached<'a> {
    pub name: &'a [u8],
    pub kind: i32,
    pub size: u64,
}

/// The places of the medias and of the files in their lists
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Plan {
    /// The ones that matter most come first
    pub downloads: Vec<usize>,
    pub removals: Vec<usize>,
    /// Without the files that nobody wants
    pub usage: u64,
    pub limit: u64,
    /// The downloads stop there: the next ones need some place
    pub full: u64,
}

/// The ones that matter most come first
type Rank = (Reverse<bool>, Reverse<i32>, Reverse<i64>, i32, i32);

struct Item {
    rank: Rank,
    media: usize,
    file: Option<usize>,
    size: u64,
}

/// The sizes of the files of a kind that are there give the one of a media
fn estimate(kind: i32, files: &[Cached]) -> u64 {
    let sizes = files.iter().filter(|file| file.kind == kind);
    let sizes: Vec<u64> = sizes.map(|file| file.size).collect();
    if sizes.len() < 5 {
        return kind_of(kind).size;
    }
    sizes.iter().sum::<u64>() / sizes.len() as u64
}

/// All the medias, and those that can be removed from the last one to the first
struct Planner {
    plan: Plan,
    /// The size once the plan is done
    size: u64,
    /// The files that are there, the ones that matter least first
    lowest: VecDeque<(Rank, usize, u64)>,
}

impl Planner {
    fn remove_lowest(&mut self) -> bool {
        let Some((_, file, size)) = self.lowest.pop_front() else {
            return false;
        };
        self.plan.removals.push(file);
        self.size = self.size.saturating_sub(size);
        true
    }

    /// Whether there is place for it, once what matters less is removed
    fn has_place(&self, item: &Item) -> bool {
        let is_right = |size: u64| size.saturating_add(item.size) <= self.plan.full;
        let mut size = self.size;
        let mut others = self
            .lowest
            .iter()
            .take_while(|(rank, ..)| item.rank < *rank);
        while !is_right(size) {
            let Some((_, _, other)) = others.next() else {
                return false;
            };
            size = size.saturating_sub(*other);
        }
        true
    }

    fn download(&mut self, item: &Item) {
        if !self.has_place(item) {
            return;
        }
        while self.size.saturating_add(item.size) > self.plan.full && self.remove_lowest() {}
        self.plan.downloads.push(item.media);
        self.size += item.size;
    }
}

/// `image` is the kind that the lists show, and `setting` the one of `limit`.
pub fn plan(
    medias: &[Media],
    files: &[Cached],
    image: Option<i32>,
    setting: &[u8],
    disk: Option<Disk>,
) -> Plan {
    let places = files.iter().enumerate();
    let places: HashMap<_, _> = places
        .map(|(i, file)| ((file.kind, file.name), i))
        .collect();
    let mut estimates = HashMap::new();
    let mut items: Vec<Item> = Vec::new();
    for (place, media) in medias.iter().enumerate() {
        let file = places.get(&(media.kind, media.name)).copied();
        let size = match (file, u64::try_from(media.size)) {
            (Some(file), _) => files[file].size,
            (None, Ok(size @ 1..)) => size,
            _ => *estimates
                .entry(media.kind)
                .or_insert_with(|| estimate(media.kind, files)),
        };
        let tier = Reverse(tier(media.kind, image));
        let viewed = Reverse(media.viewed);
        items.push(Item {
            rank: (
                Reverse(media.is_pinned),
                tier,
                viewed,
                media.game,
                media.kind,
            ),
            media: place,
            file,
            size,
        });
    }
    items.sort_by_key(|item| item.rank);

    // the ones of a game that is gone, or of a kind that the player does not want any more
    let wanted: HashSet<usize> = items.iter().filter_map(|item| item.file).collect();
    let mut removals: Vec<usize> = (0..files.len())
        .filter(|file| !wanted.contains(file))
        .collect();
    removals.sort_by_key(|file| (files[*file].kind, files[*file].name));
    let kept = files.iter().enumerate().filter(|(i, _)| wanted.contains(i));
    let usage = kept.map(|(_, file)| file.size).sum();
    let limit = limit(setting, disk, usage);
    let full = if limit == u64::MAX {
        limit
    } else {
        limit / 10 * 9
    };

    let there = items.iter().rev();
    let there = there.filter_map(|item| Some((item.rank, item.file?, item.size)));
    let mut planner = Planner {
        lowest: there.collect(),
        size: usage,
        plan: Plan {
            downloads: Vec::new(),
            removals,
            usage,
            limit,
            full,
        },
    };
    if usage > limit {
        while planner.size > full && planner.remove_lowest() {}
    }
    let missing = items.iter().filter(|item| item.file.is_none());
    missing.for_each(|item| planner.download(item));
    planner.plan
}

/// The most games whose media wait on demand: the oldest request leaves the queue.
pub const DEMAND_LIMIT: usize = 50;

/// The order of the on-demand queue after `path` is requested: `None` is the new request at the front, and `Some`
/// is the place of an older request to keep after it. The latest selection replaces an older one of the same game,
/// and the oldest requests leave the queue above `DEMAND_LIMIT`.
pub fn demand_order(paths: &[&[u8]], path: &[u8]) -> Vec<Option<usize>> {
    let mut order = Vec::with_capacity(paths.len().saturating_add(1));
    order.push(None);
    order.extend(
        paths
            .iter()
            .enumerate()
            .filter(|(_, queued)| **queued != path)
            .map(|(place, _)| Some(place)),
    );
    order.truncate(DEMAND_LIMIT);
    order
}

/// The media types fetched from the library, the ones that matter most first (`image` is the media shown, or None).
pub fn wanted_types(wanted: &[bool], image: Option<i32>) -> Vec<usize> {
    let mut types: Vec<usize> = (0..KINDS.len())
        .filter(|index| wanted.get(*index).copied().unwrap_or(false))
        .collect();
    types.sort_by_key(|index| Reverse(tier(i32::try_from(*index).unwrap_or(0), image)));
    types
}

/// The types that are missing from the cache, in their order. `directories` and `files` have one text for each of
/// `types`, at the same place. `exists` receives the path of the cached file.
pub fn missing_types(
    types: &[i32],
    directories: &[&[u8]],
    files: &[&[u8]],
    exists: impl Fn(&[u8]) -> bool,
) -> Vec<i32> {
    types
        .iter()
        .zip(directories.iter().zip(files))
        .filter(|(_, (directory, file))| {
            !file.is_empty() && !exists(&[directory, &b"/"[..], file].concat())
        })
        .map(|(kind, _)| *kind)
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    const COVER: i32 = 0;
    const MANUAL: i32 = 1;
    const VIDEO: i32 = 5;

    fn media(name: &'static str, kind: i32, game: i32, size: i64) -> Media<'static> {
        Media {
            name: name.as_bytes(),
            kind,
            game,
            viewed: 0,
            size,
            is_pinned: false,
        }
    }

    fn file(name: &'static str, kind: i32, size: u64) -> Cached<'static> {
        Cached {
            name: name.as_bytes(),
            kind,
            size,
        }
    }

    #[test]
    fn limits() {
        let disk = |total, available| {
            Some(Disk {
                total: total * GB,
                available: available * GB,
            })
        };
        assert_eq!(limit(b"auto", None, 0), 2 * GB);
        assert_eq!(limit(b"", disk(50, 40), 0), 5 * GB);
        assert_eq!(limit(b"auto", disk(1000, 900), 0), 10 * GB);
        assert_eq!(limit(b"2048", disk(1000, 900), 0), 2 * GB);
        assert_eq!(limit(b"unlimited", None, 0), u64::MAX);
        assert_eq!(limit(b"unlimited", disk(1000, 7), GB), 3 * GB);
        assert_eq!(limit(b"20480", disk(1000, 1), GB), GB);
        assert_eq!(
            (tier(VIDEO, None), tier(VIDEO, Some(VIDEO)), tier(99, None)),
            (1, 6, 3)
        );
    }

    #[test]
    fn plans() {
        let mega = |count: u64| count * MB;
        let size = |count: i64| count * 1024 * 1024;
        let medias = [
            media("v1", VIDEO, 1, size(40)),
            media("c1", COVER, 1, size(1)),
            media("m2", MANUAL, 2, size(30)),
            media("v2", VIDEO, 2, size(50)),
        ];
        let files = [
            file("old", COVER, mega(5)),
            file("v1", VIDEO, mega(40)),
            file("m2", MANUAL, mega(30)),
        ];
        // up to 90 MB: the cover is there, and the second video does not replace the first one
        let found = plan(&medias, &files, None, b"100", None);
        assert_eq!(
            (&found.downloads[..], &found.removals[..]),
            (&[1][..], &[0][..])
        );
        assert_eq!(
            (found.usage, found.limit, found.full),
            (mega(70), mega(100), 94_371_840)
        );

        // up to 45 MB: the first video goes
        let found = plan(&medias, &files, None, b"50", None);
        assert_eq!(
            (&found.downloads[..], &found.removals[..]),
            (&[1][..], &[0, 1][..])
        );

        // the video that the player pinned comes before the others
        let mut pinned = medias;
        pinned[3].is_pinned = true;
        let found = plan(&pinned, &files, None, b"100", None);
        assert_eq!(
            (&found.downloads[..], &found.removals[..]),
            (&[3, 1][..], &[0, 1][..])
        );
    }

    #[test]
    fn estimates() {
        let files: Vec<_> = (0..5).map(|size| file("", VIDEO, size * 10)).collect();
        assert_eq!(estimate(VIDEO, &files), 20);
        assert_eq!(estimate(VIDEO, &files[1..]), 10 * MB);
        assert_eq!(estimate(99, &files), 250 * KB);
    }

    #[test]
    fn types_wanted_and_missing() {
        let mut wanted = vec![false; 18];
        wanted[0] = true; // cover tier 6
        wanted[4] = true; // bezel tier 3
        wanted[11] = true; // wheel tier 5
        wanted[2] = true; // walkthrough tier 2
        assert_eq!(wanted_types(&wanted, Some(4)), [0, 4, 11, 2]);
        assert_eq!(wanted_types(&wanted, Some(2)), [0, 2, 11, 4]);
        assert!(wanted_types(&[false; 18], None).is_empty());

        let dirs = [&b"/cache/covers"[..], b"/cache/manuals", b"/cache/wheels"];
        let files = [&b"1.png"[..], b"", b"w.png"];
        let missing = missing_types(&[0, 1, 2], &dirs, &files, |path| {
            path == b"/cache/covers/1.png"
        });
        assert_eq!(missing, [2]);

        // The place of a type in the list is not its number
        let missing = missing_types(&[11, 5, 0], &dirs, &files, |path| {
            path == b"/cache/covers/1.png"
        });
        assert_eq!(missing, [0]);
        assert_eq!(DEMAND_LIMIT, 50);
    }

    #[test]
    fn demand_orders_the_queue() {
        assert_eq!(demand_order(&[], b"a"), [None]);
        assert_eq!(
            demand_order(&[b"a", b"b", b"c"], b"b"),
            [None, Some(0), Some(2)]
        );
        assert_eq!(
            demand_order(&[b"a", b"b", b"a", b"c"], b"a"),
            [None, Some(1), Some(3)]
        );

        let names: Vec<Vec<u8>> = (0..60).map(|at| at.to_string().into_bytes()).collect();
        let paths: Vec<&[u8]> = names.iter().map(Vec::as_slice).collect();
        let order = demand_order(&paths, b"new");
        assert_eq!(order.len(), DEMAND_LIMIT);
        assert_eq!(order[0], None);
        assert_eq!(order[1], Some(0));
        assert_eq!(order[DEMAND_LIMIT - 1], Some(DEMAND_LIMIT - 2));

        let order = demand_order(&paths, b"59");
        assert_eq!((order.len(), order[0], order[49]), (50, None, Some(48)));
        assert!(!order.contains(&Some(59)));
    }
}
