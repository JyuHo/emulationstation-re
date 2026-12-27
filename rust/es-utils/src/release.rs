//! The last release of EmulationStation-RE, that `latest.json` describes, and the order of the versions.

use crate::json::Json;
use crate::json_view::View;
use std::cmp::Ordering;
use std::collections::BTreeMap;

const FORMAT: i64 = 1;

#[derive(Debug, Default, PartialEq, Eq)]
pub struct Package {
    pub file: Vec<u8>,
    pub sha256: Vec<u8>,
    pub size: u64,
}

#[derive(Debug, Default)]
pub struct Release {
    /// Without the `v` of the tag
    pub version: Vec<u8>,
    pub tag: Vec<u8>,
    pub date: Vec<u8>,
    pub page: Vec<u8>,
    /// By platform: `arch-x86_64`
    pub packages: BTreeMap<Vec<u8>, Package>,
}

fn is_sha256(text: &[u8]) -> bool {
    text.len() == 64 && text.iter().all(is_small_hex)
}

fn is_small_hex(byte: &u8) -> bool {
    matches!(byte, b'0'..=b'9' | b'a'..=b'f')
}

impl Release {
    /// The error is a sentence for the log.
    pub fn parse(json: &[u8]) -> Result<Self, &'static str> {
        const NOT_AN_OBJECT: &str = "not a JSON object";
        let json = Json::parse(json).map_err(|_| NOT_AN_OBJECT)?;
        let root = View::root(&json);
        if !root.is_object() {
            return Err(NOT_AN_OBJECT);
        }
        if root.get("format").integer() != Some(FORMAT) {
            return Err("unknown format");
        }
        let text = |name| root.get(name).text().to_vec();
        let version = text("version");
        let version = version.strip_prefix(b"v").unwrap_or(&version);
        if !version.first().is_some_and(u8::is_ascii_digit) {
            return Err("no version");
        }
        let packages = root.get("packages").fields().filter_map(|item| {
            let package = Package {
                file: item.get("file").text().to_vec(),
                sha256: item.get("sha256").text().to_vec(),
                size: item.get("size").integer().unwrap_or(0),
            };
            // never install what cannot be checked, nor out of the folder of the downloads
            let is_safe = !package.file.is_empty() && !package.file.contains(&b'/');
            let is_safe = is_safe && is_sha256(&package.sha256);
            is_safe.then(|| (item.name().to_vec(), package))
        });
        Ok(Self {
            version: version.to_vec(),
            tag: text("tag"),
            date: text("date"),
            page: text("url"),
            packages: packages.collect(),
        })
    }
}

/// The tag of the newest version, pre-releases included, in the list of releases of the GitHub API. Those that are not
/// versions are left out: the tag becomes a part of the address of the download.
pub fn newest(json: &[u8]) -> Option<Vec<u8>> {
    let json = Json::parse(json).ok()?;
    let tags = View::root(&json)
        .items()
        .map(|release| release.get("tag_name").text());
    let newest = tags
        .filter(|tag| is_tag(tag))
        .reduce(|newest, tag| match compare(tag, newest) {
            Ordering::Greater => tag,
            _ => newest,
        });
    newest.map(<[u8]>::to_vec)
}

/// `v4.0.0` or `v4.0.0-beta.2`
fn is_tag(tag: &[u8]) -> bool {
    let Some(version) = tag.strip_prefix(b"v") else {
        return false;
    };
    let end = version.iter().position(|byte| *byte == b'-');
    let (numbers, suffix) = version.split_at(end.unwrap_or(version.len()));
    let is_number = |number: &[u8]| !number.is_empty() && number.iter().all(u8::is_ascii_digit);
    let is_of_suffix = |byte: &u8| byte.is_ascii_alphanumeric() || *byte == b'.';
    numbers.split(|byte| *byte == b'.').all(is_number)
        && suffix.len() != 1
        && suffix.iter().skip(1).all(is_of_suffix)
}

/// What follows the numbers of a version, from the oldest to the newest
#[derive(PartialEq, Eq, PartialOrd, Ord)]
enum Kind<'a> {
    /// `rc1`
    Before(&'a [u8]),
    Release,
    /// `3-gabcdef0`: how many commits after the release
    After(u64),
}

/// The number at the start, the largest one if it is too large, and what follows it
fn number(text: &[u8]) -> Option<(u64, &[u8])> {
    let end = text.iter().position(|byte| !byte.is_ascii_digit());
    let (digits, rest) = text.split_at(end.unwrap_or(text.len()));
    let add = |value: u64, digit: &u8| {
        let value = value.saturating_mul(10);
        value.saturating_add(u64::from(digit - b'0'))
    };
    (!digits.is_empty()).then(|| (digits.iter().fold(0, add), rest))
}

/// How many commits after the release, for what `git describe` writes
fn commits(text: &[u8]) -> Option<u64> {
    let (commits, rest) = number(text)?;
    let hash = rest.strip_prefix(b"-g")?;
    let hash = hash.strip_suffix(b"-dirty").unwrap_or(hash);
    (!hash.is_empty() && hash.iter().all(is_small_hex)).then_some(commits)
}

fn split(version: &[u8]) -> (Vec<u64>, Kind<'_>) {
    let mut rest = match version {
        [b'v' | b'V', rest @ ..] => rest,
        _ => version,
    };
    let mut numbers = Vec::new();
    while let Some((value, after)) = number(rest) {
        numbers.push(value);
        rest = after;
        match after {
            [b'.', next @ ..] if next.first().is_some_and(u8::is_ascii_digit) => rest = next,
            _ => break,
        }
    }
    if let [b'-' | b'+' | b'.' | b'~', after @ ..] = rest {
        rest = after;
    }
    let kind = match commits(rest) {
        _ if rest.is_empty() => Kind::Release,
        Some(commits) => Kind::After(commits),
        None => Kind::Before(rest),
    };
    (numbers, kind)
}

/// The digits at the start without their zeros on the left, and what follows them
fn digits(text: &[u8]) -> Option<(&[u8], &[u8])> {
    let end = text.iter().position(|byte| !byte.is_ascii_digit());
    let (digits, rest) = text.split_at(end.unwrap_or(text.len()));
    let zeros = digits.iter().take_while(|digit| **digit == b'0').count();
    (!digits.is_empty()).then(|| (&digits[zeros..], rest))
}

/// As texts, but with their numbers compared as numbers: `beta.2` is before `beta.10`
fn compare_suffixes(mut a: &[u8], mut b: &[u8]) -> Ordering {
    while let ([first_a, next_a @ ..], [first_b, next_b @ ..]) = (a, b) {
        let order;
        if let (Some((number_a, after_a)), Some((number_b, after_b))) = (digits(a), digits(b)) {
            let by_value = || number_a.cmp(number_b);
            order = number_a.len().cmp(&number_b.len()).then_with(by_value);
            (a, b) = (after_a, after_b);
        } else {
            order = first_a.cmp(first_b);
            (a, b) = (next_a, next_b);
        }
        if order.is_ne() {
            return order;
        }
    }
    a.len().min(1).cmp(&b.len().min(1))
}

/// The numbers one by one: `1.10` is after `1.9`, and `1.2` is `1.2.0`. Then `1.2.0-rc1` is before `1.2.0`, and
/// `1.2.0-3-gabcdef0` after it.
pub fn compare(a: &[u8], b: &[u8]) -> Ordering {
    let ((mut a, kind_a), (mut b, kind_b)) = (split(a), split(b));
    let count = a.len().max(b.len());
    a.resize(count, 0);
    b.resize(count, 0);
    a.cmp(&b).then_with(|| match (kind_a, kind_b) {
        (Kind::Before(a), Kind::Before(b)) => compare_suffixes(a, b),
        (a, b) => a.cmp(&b),
    })
}

/// `4.0.0-beta.1`
pub fn is_pre_release(version: &[u8]) -> bool {
    matches!(split(version).1, Kind::Before(_))
}

/// What to do with the latest version of the channel.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Offer {
    UpToDate,
    Newer,
    /// The stable channel is chosen with a pre-release installed: its latest version is older
    Back,
}

pub fn can_go_back(is_stable_channel: bool, installed: &[u8]) -> bool {
    is_stable_channel && is_pre_release(installed)
}

pub fn offer(latest: &[u8], installed: &[u8], is_stable_channel: bool) -> Offer {
    if compare(latest, installed) == Ordering::Greater {
        Offer::Newer
    } else if can_go_back(is_stable_channel, installed) {
        Offer::Back
    } else {
        Offer::UpToDate
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn offers() {
        assert_eq!(offer(b"3.3.4", b"3.3.3", true), Offer::Newer);
        assert_eq!(offer(b"3.3.3", b"3.3.3", true), Offer::UpToDate);
        assert_eq!(offer(b"3.3.3", b"4.0.0-beta.1", true), Offer::Back);
        assert_eq!(offer(b"3.3.3", b"4.0.0-beta.1", false), Offer::UpToDate);
        assert_eq!(offer(b"4.0.0", b"4.0.0-beta.1", true), Offer::Newer);
    }

    #[test]
    fn order_of_the_versions() {
        let versions = [
            "0.0.0-dev",
            "0.1.0",
            "1.1.9",
            "1.2.0-alpha",
            "1.2.0-alpha.2",
            "1.2.0-alpha.2-5-gabcdef0",
            "1.2.0-alpha.10",
            "1.2.0-beta.99999999999999999999998",
            "1.2.0-beta.99999999999999999999999",
            "1.2.0-rc1",
            "1.2.0-rc2",
            "v1.2",
            "1.2.0-3-gabcdef0",
            "1.2.0-12-g1234567-dirty",
            "1.2.0-99999999999999999999999-ga",
            "1.10.0",
            "2.99999999999999999999999",
        ];
        for (i, a) in versions.iter().enumerate() {
            for (j, b) in versions.iter().enumerate() {
                assert_eq!(compare(a.as_bytes(), b.as_bytes()), i.cmp(&j), "{a} {b}");
            }
        }
        assert_eq!(compare(b"1.2", b"V1.2.0"), Ordering::Equal);
        assert_eq!(compare(b"1.2-rc02", b"1.2-rc2"), Ordering::Equal);
    }

    #[test]
    fn pre_releases() {
        for version in ["4.0.0-beta.1", "v4.0.0-alpha.3-5-gabcdef0", "1.2.0-rc1"] {
            assert!(is_pre_release(version.as_bytes()), "{version}");
        }
        for version in ["4.0.0", "v3.3.2", "3.3.2-5-gabcdef0"] {
            assert!(!is_pre_release(version.as_bytes()), "{version}");
        }
    }

    #[test]
    fn newest_of_the_list() {
        let of = |tags: &[&str]| {
            let list = tags.iter().map(|tag| format!(r#"{{"tag_name":"{tag}"}}"#));
            let json = format!("[5,{{}},{}]", list.collect::<Vec<_>>().join(","));
            newest(json.as_bytes()).map(|tag| String::from_utf8(tag).unwrap())
        };
        let found = of(&["v3.2.9", "v4.0.0-alpha.10", "v4.0.0-alpha.2", "v3.10.0"]);
        assert_eq!(found.as_deref(), Some("v4.0.0-alpha.10"));
        let found = of(&["v4.0.0-rc1", "v4.0.0", "v3.2.9"]);
        assert_eq!(found.as_deref(), Some("v4.0.0"));
        assert_eq!(
            of(&["nightly", "9.0", "v9/../x", "v9-", "v9.", "v", "v9-a-b"]),
            None
        );
        assert_eq!(newest(br#"{"message":"API rate limit exceeded"}"#), None);
        assert_eq!(newest(b"not json"), None);
    }

    #[test]
    fn only_packages_that_can_be_checked() {
        let sha = "a".repeat(64);
        let json = format!(
            r#"{{"format":1,"version":"v1.2.0","tag":"v1.2.0","packages":{{
            "good":{{"file":"a.deb","sha256":"{sha}","size":42}},
            "folder":{{"file":"../a.deb","sha256":"{sha}"}},
            "hash":{{"file":"a.deb","sha256":"A"}}}}}}"#
        );
        let release = Release::parse(json.as_bytes()).unwrap();
        assert_eq!(release.version, b"1.2.0");
        assert_eq!(release.packages.len(), 1);
        assert_eq!(release.packages[&b"good"[..]].size, 42);
        let error = |json: &[u8]| Release::parse(json).unwrap_err();
        assert_eq!(error(b"[]"), "not a JSON object");
        assert_eq!(error(br#"{"format":2}"#), "unknown format");
        assert_eq!(error(br#"{"format":1,"version":"latest"}"#), "no version");
    }
}
