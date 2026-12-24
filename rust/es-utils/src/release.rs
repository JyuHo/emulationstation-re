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

/// The numbers one by one: `1.10` is after `1.9`, and `1.2` is `1.2.0`. Then `1.2.0-rc1` is before `1.2.0`, and
/// `1.2.0-3-gabcdef0` after it.
pub fn compare(a: &[u8], b: &[u8]) -> Ordering {
    let ((mut a, kind_a), (mut b, kind_b)) = (split(a), split(b));
    let count = a.len().max(b.len());
    a.resize(count, 0);
    b.resize(count, 0);
    a.cmp(&b).then_with(|| kind_a.cmp(&kind_b))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn order_of_the_versions() {
        let versions = [
            "0.0.0-dev",
            "0.1.0",
            "1.1.9",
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
