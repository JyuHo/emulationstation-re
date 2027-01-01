//! The rules of the challenges outside the definitions and the referee: the address of the
//! server and its cache file, the folders of definitions, the order in which they are shown,
//! the run that is sent to a server, and the file of the player that a challenge plays.

use crate::case;
use crate::challenge::{Challenge, Period};
use crate::challenge_history::now;
use crate::compare;
use crate::json_write::Writer;
use crate::md5::Md5;
use crate::path;
use crate::text;
use std::collections::HashSet;

/// The address typed by the player, without spaces around it nor slashes at its end, or nothing
/// when it does not start with `http://` or `https://`.
///
/// The comparison of the scheme ignores capital letters. What is not UTF-8 is kept as it is, as in
/// `Utils::String::toLower`, and a zero byte has the same effect as in `Utils::String::startsWith`
/// for the scheme (it never contains one).
pub fn normalize_url(url: &[u8]) -> Vec<u8> {
    let mut result = text::trim(url).to_vec();
    while result.ends_with(b"/") {
        result.pop();
    }
    let lower = case::lower(&result);
    for scheme in [b"https://".as_slice(), b"http://".as_slice()] {
        if text::starts_with(&lower, scheme) && lower.len() > scheme.len() {
            return result;
        }
    }
    Vec::new()
}

/// `<cache_root>/challenges/<md5(trim(server_url))>.json`: each server has its own cached list.
pub fn cache_path(cache_root: &[u8], server_url: &[u8]) -> Vec<u8> {
    let url = text::trim(server_url);
    let mut sum = Md5::new();
    sum.update(url);
    let sum = crate::hex(&sum.digest());
    let mut result = cache_root.to_vec();
    result.extend_from_slice(b"/challenges/");
    result.extend_from_slice(sum.as_bytes());
    result.extend_from_slice(b".json");
    result
}

/// The `.json` files among `files`, sorted as `std::sort` sorts `std::string` (byte order) and
/// whether the extension is `.json` without regard to case.
pub fn json_files(files: &[Vec<u8>]) -> Vec<Vec<u8>> {
    let mut selected: Vec<&[u8]> = files.iter().map(Vec::as_slice).collect();
    selected.sort_unstable();
    selected
        .into_iter()
        .filter(|file| case::lower(path::extension(file, true)) == b".json")
        .map(<[u8]>::to_vec)
        .collect()
}

/// One definition before it is ordered: its id, its state and the days it has left.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct OrderItem {
    pub id: Vec<u8>,
    pub state: u8,
    pub days: i64,
}

/// Keeps the first definition of each id, then puts the ones that end first first. The sort is
/// stable, as `std::ranges::stable_sort` with `(state, days < 0, days)`.
pub fn load_order(items: &[OrderItem]) -> Vec<usize> {
    let mut known: HashSet<&[u8]> = HashSet::new();
    let mut kept: Vec<usize> = items
        .iter()
        .enumerate()
        .filter(|(_, item)| known.insert(&item.id))
        .map(|(index, _)| index)
        .collect();
    kept.sort_by_key(|&index| {
        let item = &items[index];
        (item.state, item.days < 0, item.days)
    });
    kept
}

/// The state and the days of `period` as `Challenge::state` and `es_challenge_period` give them.
pub fn state_days(period: Period) -> (u8, i64) {
    match period {
        Period::Running(left) => (0, left.unwrap_or(-1)),
        Period::Coming(left) => (1, left),
        Period::Over => (2, -1),
    }
}

/// The JSON body that `ChallengeServer::send` posts for a run: the same keys in the same order.
pub struct SentRun<'a> {
    pub key: &'a [u8],
    pub player: &'a [u8],
    pub score: i64,
    pub seconds: i64,
    pub finished: bool,
    pub time: i64,
}

pub fn send_body(run: &SentRun) -> Vec<u8> {
    let mut json = Writer::new(None);
    json.open(b'{');
    json.key(b"key");
    json.text(run.key);
    json.key(b"player");
    json.text(run.player);
    json.key(b"score");
    json.plain(run.score);
    json.key(b"seconds");
    json.plain(run.seconds);
    json.key(b"finished");
    json.plain(run.finished);
    json.key(b"time");
    json.plain(run.time);
    json.close(b'}');
    json.as_text().to_vec()
}

/// The index of the first game whose system is the one of the challenge and that shares a name
/// with it, as `knownGame` does with `std::ranges::find_first_of`.
pub fn known_game_index<'a>(
    system: &[u8],
    names: &[Vec<u8>],
    games: impl IntoIterator<Item = (&'a [u8], &'a [Vec<u8>])>,
) -> Option<usize> {
    games
        .into_iter()
        .enumerate()
        .find_map(|(index, (other_system, other_names))| {
            let same = other_names
                .iter()
                .any(|name| names.iter().any(|wanted| wanted == name));
            (other_system == system && same).then_some(index)
        })
}

/// The file of the challenge among the files of its system: the first name of the challenge that
/// is the stem of a file, without regard to case; remote files are skipped.
pub fn find_file_index(names: &[Vec<u8>], files: &[(&[u8], bool)]) -> Option<usize> {
    for name in names {
        for (index, (file, remote)) in files.iter().enumerate() {
            if !*remote && compare::compare_ignore_case(path::stem(file), name) == 0 {
                return Some(index);
            }
        }
    }
    None
}

/// Checks the MD5 of the game in the archive, then the one of the game alone, against the hashes
/// of the challenge. `md5` is called in that order and stops at the first match.
pub fn right_version_hashes(hashes: &[Vec<u8>], mut md5: impl FnMut(bool) -> Vec<u8>) -> bool {
    for in_archive in [true, false] {
        let sum = case::lower(&md5(in_archive));
        if hashes.iter().any(|hash| hash.as_slice() == sum.as_slice()) {
            return true;
        }
    }
    false
}

/// The order of the collected definitions: the ids are those of `Challenge`, as `challenges_order`
/// uses them with the current day.
pub fn order_challenges(challenges: &[&Challenge]) -> Vec<usize> {
    let today = now().div_euclid(86_400);
    let items: Vec<OrderItem> = challenges
        .iter()
        .map(|challenge| {
            let (state, days) = state_days(challenge.period(today));
            OrderItem {
                id: challenge.id.clone(),
                state,
                days,
            }
        })
        .collect();
    load_order(&items)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn bytes(text: &str) -> Vec<u8> {
        text.as_bytes().to_vec()
    }

    #[test]
    fn urls() {
        assert_eq!(
            normalize_url(b"  https://example.org///  "),
            b"https://example.org"
        );
        assert_eq!(normalize_url(b" HTTP://a/b/ "), b"HTTP://a/b");
        assert_eq!(normalize_url(b"http://"), Vec::<u8>::new());
        assert_eq!(normalize_url(b"https:///"), Vec::<u8>::new());
        assert_eq!(normalize_url(b"ftp://example.org"), Vec::<u8>::new());
        assert_eq!(normalize_url(b""), Vec::<u8>::new());
        assert_eq!(normalize_url(b" /// "), Vec::<u8>::new());
        let weird = b" \x00https://a\xff/ ";
        assert_eq!(normalize_url(weird), Vec::<u8>::new());
        assert_eq!(normalize_url(b"  HtTpS://a/\x00/b// "), b"HtTpS://a/\x00/b");
    }

    #[test]
    fn cached_lists_and_files() {
        let mut md5 = Md5::new();
        md5.update(b"https://example.org");
        assert_eq!(
            cache_path(b"/cache", b"  https://example.org  "),
            format!("/cache/challenges/{}.json", crate::hex(&md5.digest())).into_bytes()
        );
        let files = vec![
            b"b.JSON".to_vec(),
            b"a.json".to_vec(),
            b"c.json.bak".to_vec(),
            b"d".to_vec(),
            b"e.Json\x00".to_vec(),
            b"\xff.json".to_vec(),
            b"a.json".to_vec(),
        ];
        assert_eq!(
            json_files(&files),
            [
                b"a.json".to_vec(),
                b"a.json".to_vec(),
                b"b.JSON".to_vec(),
                b"\xff.json".to_vec()
            ]
        );
    }

    #[test]
    fn orders_keep_first_and_stable() {
        let item = |id: &[u8], state: u8, days: i64| OrderItem {
            id: id.to_vec(),
            state,
            days,
        };
        let items = [
            item(b"over", 2, -1),
            item(b"run-1", 0, -1),
            item(b"coming", 1, 3),
            item(b"run0", 0, 2),
            item(b"run1", 0, 0),
            item(b"over", 0, 0),
            item(b"run0", 0, 9),
            item(b"coming", 1, 1),
        ];
        assert_eq!(load_order(&items), vec![4, 3, 1, 2, 0]);
        assert_eq!(load_order(&[]), Vec::<usize>::new());
        assert_eq!(state_days(Period::Running(Some(4))), (0, 4));
        assert_eq!(state_days(Period::Running(None)), (0, -1));
        assert_eq!(state_days(Period::Coming(2)), (1, 2));
        assert_eq!(state_days(Period::Over), (2, -1));
    }

    #[test]
    fn sent_bodies() {
        let run = SentRun {
            key: b"k\"\\\x01\xff",
            player: b"player\n",
            score: -12,
            seconds: 61,
            finished: true,
            time: i64::MAX,
        };
        let mut expected = br#"{"key":"k\"\\\u0001"#.to_vec();
        expected.push(0xff);
        expected.extend_from_slice(
            br#"","player":"player\n","score":-12,"seconds":61,"finished":true,"time":9223372036854775807}"#,
        );
        assert_eq!(send_body(&run), expected);
    }

    #[test]
    fn games_and_hashes() {
        let names = vec![bytes("A"), bytes("B")];
        let other = [b"B".to_vec()];
        assert_eq!(
            known_game_index(b"gb", &names, [(&b"gb"[..], &other[..])]),
            Some(0)
        );
        assert_eq!(
            known_game_index(b"gb", &names, [(&b"GB"[..], &other[..])]),
            None
        );
        let games = [b"D".to_vec(), b"C".to_vec()];
        assert_eq!(
            known_game_index(b"gb", &names, [(&b"gb"[..], &games[..])]),
            None
        );

        let files = [
            (&b"/roms/a.bin"[..], false),
            (&b"/roms/B.ZIP"[..], true),
            (&b"/roms/b.zip"[..], false),
        ];
        assert_eq!(find_file_index(&names, &files), Some(0));
        assert_eq!(find_file_index(&[bytes("B")], &files), Some(2));
        assert_eq!(find_file_index(&[bytes("missing")], &files), None);

        let hashes = vec![b"abcd".to_vec()];
        let mut calls = Vec::new();
        assert!(right_version_hashes(&hashes, |archive| {
            calls.push(archive);
            b"ABCD".to_vec()
        }));
        assert_eq!(calls, [true]);
        calls.clear();
        assert!(right_version_hashes(&hashes, |archive| {
            calls.push(archive);
            if archive {
                b"other".to_vec()
            } else {
                b"abcd".to_vec()
            }
        }));
        assert_eq!(calls, [true, false]);
        calls.clear();
        assert!(!right_version_hashes(&hashes, |archive| {
            calls.push(archive);
            b"other".to_vec()
        }));
        assert_eq!(calls, [true, false]);
    }
}
