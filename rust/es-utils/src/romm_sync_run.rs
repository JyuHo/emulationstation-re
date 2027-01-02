//! What a synchronization of the library compares, and what it chooses.

use crate::case;
use crate::path;
use crate::romm_catalog::Record;
use crate::romm_collections::Stored;
use std::collections::{BTreeMap, BTreeSet, HashMap};

/// The games of a library, by their number on the server
pub type Games = BTreeMap<i32, Record>;

/// How many games are new, and how many are gone.
pub fn changes(previous: &Games, games: &Games) -> (usize, usize) {
    let missing = |from: &Games, other: &Games| {
        let ids = from.keys();
        ids.filter(|id| !other.contains_key(id)).count()
    };
    (missing(games, previous), missing(previous, games))
}

/// The medias that changed on the server, with the names of their files: the ones of the cache are old.
pub fn stale_medias<'a>(previous: &Games, games: &'a Games) -> Vec<(usize, &'a [u8])> {
    let mut stale = Vec::new();
    for (id, game) in games {
        let Some(old) = previous.get(id) else {
            continue;
        };
        for (media, file) in game.media_file.iter().enumerate() {
            if !file.is_empty() && old.media_url[media] != game.media_url[media] {
                stale.push((media, &file[..]));
            }
        }
    }
    stale
}

/// The games whose medias can be in the cache: the other ones are on the device, or are not shown.
pub fn candidates<'a>(
    games: &'a Games,
    hidden_systems: &[Vec<u8>],
    is_here: impl Fn(&Record) -> bool,
) -> Vec<&'a Record> {
    let is_shown = |game: &&Record| {
        game.in_playlist <= 0 && !hidden_systems.contains(&game.system) && !is_here(game)
    };
    games.values().filter(is_shown).collect()
}

/// The games of the favorites and of the collections that the player chose: their medias stay longer.
pub fn pinned(games: &Games, collections: &[Stored], chosen: &[Vec<u8>]) -> BTreeSet<i32> {
    let ids: HashMap<(&[u8], &[u8]), i32> = games
        .values()
        .map(|game| ((&game.system[..], &game.file_name[..]), game.rom_id))
        .collect();
    collections
        .iter()
        .filter(|collection| collection.favorite || chosen.contains(&collection.key))
        .flat_map(|collection| &collection.games)
        .filter_map(|(system, file)| ids.get(&(&system[..], &file[..])).copied())
        .collect()
}

/// Whether a file of the library keeps the games of a system.
pub fn is_snapshot(file: &[u8]) -> bool {
    case::lower(path::extension(file, true)) == b".xml"
}

/// Whether a file keeps the games of a system that has none any more.
pub fn is_stale_snapshot<T>(file: &[u8], systems: &BTreeMap<&[u8], T>) -> bool {
    is_snapshot(file) && !systems.contains_key(path::stem(file))
}

/// Whether a page is the last one. `total` is not known by the old servers: their last page is a short one.
pub fn is_last_page(count: usize, total: Option<i64>, offset: i32, page_size: usize) -> bool {
    count == 0
        || match total {
            Some(total @ 0..) => i64::from(offset) >= total,
            _ => count < page_size,
        }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn game(id: i32, system: &str, file: &str) -> Record {
        let mut game = Record {
            rom_id: id,
            system: system.into(),
            file_name: file.into(),
            ..Record::default()
        };
        game.media_url.fill(b"/a.png".to_vec());
        game.media_file.fill(b"1.png".to_vec());
        game
    }

    fn library(games: &[Record]) -> Games {
        let games = games.iter().cloned();
        games.map(|game| (game.rom_id, game)).collect()
    }

    #[test]
    fn new_and_gone_games() {
        let (a, b, c) = (
            game(1, "snes", "a"),
            game(2, "snes", "b"),
            game(3, "snes", "c"),
        );
        let before = library(&[a.clone(), b]);
        assert_eq!(changes(&before, &library(&[a])), (0, 1));
        assert_eq!(changes(&before, &before), (0, 0));
        assert_eq!(changes(&library(&[]), &before), (2, 0));
        assert_eq!(changes(&before, &library(&[c])), (1, 2));
    }

    #[test]
    fn medias_that_changed() {
        let before = library(&[game(1, "snes", "a"), game(2, "snes", "b")]);
        let mut changed = game(1, "snes", "a");
        changed.media_url[0] = b"/b.png".to_vec();
        changed.media_url[5] = b"/b.mp4".to_vec();
        changed.media_file[5].clear();
        changed.media_file[6] = b"2.png".to_vec(); // another name for the same file
        let games = library(&[changed, game(2, "snes", "b"), game(3, "snes", "c")]);
        assert_eq!(stale_medias(&before, &games), [(0, &b"1.png"[..])]);
    }

    #[test]
    fn games_of_the_cache() {
        let mut disc = game(10, "psx", "disc.cue");
        disc.in_playlist = 1;
        let games = library(&[
            game(7, "snes", "far"),
            game(8, "snes", "here"),
            game(9, "nes", "x"),
            disc,
        ]);
        let hidden = [b"nes".to_vec()];
        let found = candidates(&games, &hidden, |game| game.file_name == b"here");
        let ids: Vec<i32> = found.iter().map(|game| game.rom_id).collect();
        assert_eq!(ids, [7]);

        let collection = |key: &str, favorite, games: &[(&str, &str)]| Stored {
            key: key.into(),
            favorite,
            games: games
                .iter()
                .map(|(system, file)| (system.as_bytes().to_vec(), file.as_bytes().to_vec()))
                .collect(),
            ..Stored::default()
        };
        let collections = [
            collection("c1", true, &[("snes", "here"), ("snes", "gone")]),
            collection("c2", false, &[("psx", "disc.cue")]),
            collection("s3", false, &[("nes", "x")]),
        ];
        let chosen = [b"s3".to_vec()];
        let ids: Vec<i32> = pinned(&games, &collections, &chosen).into_iter().collect();
        assert_eq!(ids, [8, 9]);
    }

    #[test]
    fn files_and_pages() {
        let systems = BTreeMap::from([(&b"snes"[..], ())]);
        for (file, is_stale) in [
            ("/lib/snes.xml", false),
            ("/lib/nes.XML", true),
            ("/lib/nes.txt", false),
        ] {
            assert_eq!(
                is_stale_snapshot(file.as_bytes(), &systems),
                is_stale,
                "{file}"
            );
        }
        for (count, total, offset, is_last) in [
            (0, Some(100), 0, true),
            (10, Some(10), 10, true),
            (10, Some(11), 10, false),
            (10, None, 10, true),
            (500, None, 500, false),
            (500, Some(-1), 500, false),
        ] {
            assert_eq!(
                is_last_page(count, total, offset, 500),
                is_last,
                "{count} {total:?}"
            );
        }
    }
}
