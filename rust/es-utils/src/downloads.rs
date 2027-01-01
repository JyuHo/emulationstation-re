//! What ES downloads for its updates, its themes and its emulators: which addresses it asks, and what it reads there.

use crate::json::Json;
use crate::json_view::View;
use crate::numbers::to_integer;
use crate::path::parent;
use crate::release::{newest, Release};
use crate::text;

const GITHUB: &[u8] = b"https://github.com/";
const GITHUB_API: &[u8] = b"https://api.github.com/repos/";

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Level {
    Error,
    Warning,
    Info,
}

/// How far a download is
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Moved {
    /// -1 when the server does not tell the size
    pub percent: i32,
    /// The bytes that were received, or -1
    pub position: i64,
}

/// The requests and the log of ES. An error is what the user can read.
pub trait Web {
    fn read(&mut self, address: &[u8]) -> Result<Vec<u8>, Vec<u8>>;

    /// Writes the answer in a file, that only changes if all of it is received.
    fn save(
        &mut self,
        address: &[u8],
        file: &[u8],
        moved: &mut dyn FnMut(Moved),
    ) -> Result<(), Vec<u8>>;

    fn log(&mut self, level: Level, text: &[u8]);
}

/// The address of a package of a release. Stable uses the latest release, beta the tag of the release.
pub fn package_url(releases: &[u8], channel: &[u8], tag: &[u8], file: &[u8]) -> Vec<u8> {
    let mut base = releases;
    while base.last() == Some(&b'/') {
        base = &base[..base.len() - 1];
    }
    let mut address = base.to_vec();
    if channel == b"beta" {
        address.extend_from_slice(b"/download/");
        address.extend_from_slice(tag);
    } else {
        address.extend_from_slice(b"/latest/download");
    }
    address.push(b'/');
    address.extend_from_slice(file);
    address
}

/// A file to download.
#[derive(Clone, Copy)]
pub struct Download<'a> {
    pub address: &'a [u8],
    pub file: &'a [u8],
    /// What the user sees while it goes on: `Downloading Dolphin`
    pub label: &'a [u8],
    /// About how many bytes, for a server that does not tell it, or 0
    pub size: i64,
}

impl Download<'_> {
    fn percent(&self, moved: Moved) -> Option<i64> {
        if moved.percent >= 0 {
            return Some(moved.percent.into());
        }
        let is_known = self.size > 0 && moved.position > 0;
        // the size is not exact: it could go past the end
        is_known.then(|| (moved.position.saturating_mul(100) / self.size).min(100))
    }

    /// `report` receives the label, then the same with the percentage each time it changes.
    pub fn save(&self, web: &mut dyn Web, report: &mut dyn FnMut(&[u8])) -> Result<(), Vec<u8>> {
        report(self.label);
        let mut last = None;
        web.save(self.address, self.file, &mut |moved| {
            let percent = self.percent(moved);
            if let Some(percent) = percent.filter(|percent| Some(*percent) != last) {
                last = Some(percent);
                report(&[self.label, format!(" >>> {percent} %").as_bytes()].concat());
            }
        })
    }
}

/// Where GitHub describes a repository, or its releases. Nothing for another site.
fn github_api(address: &[u8]) -> Option<Vec<u8>> {
    let mut api = Vec::new();
    text::replace(address, GITHUB, GITHUB_API, |piece| api.extend(piece));
    (api != address).then_some(api)
}

fn repository(web: &mut dyn Web, address: &[u8]) -> Option<Json> {
    let answer = web.read(&github_api(address)?).ok()?;
    Json::parse(&answer).ok()
}

/// The branch that GitHub shows first
pub fn default_branch(web: &mut dyn Web, address: &[u8]) -> Vec<u8> {
    let json = repository(web, address);
    let branch = json.as_ref().map(View::root);
    let branch = branch.map_or(&b""[..], |root| root.field("default_branch"));
    let branch = if branch.is_empty() { b"master" } else { branch };
    branch.to_vec()
}

/// Downloads a branch of a repository of GitHub, as a zip file. `size`: see `Download`.
pub fn save_repository(
    web: &mut dyn Web,
    branch: &[u8],
    mut what: Download,
    report: &mut dyn FnMut(&[u8]),
) -> bool {
    if what.size == 0 {
        // GitHub gives it in kilobytes
        let size = |json: Json| View::root(&json).get("size").integer::<i64>();
        let size = repository(web, what.address).and_then(size);
        what.size = size.unwrap_or(0).saturating_mul(1024);
    }
    let address = [what.address, b"/archive/", branch, b".zip"].concat();
    let archive = Download {
        address: &address,
        ..what
    };
    archive.save(web, report).is_ok()
}

/// Reads the latest release of a channel. `releases`: the page of the releases on GitHub.
pub fn latest_release(
    web: &mut dyn Web,
    releases: &[u8],
    is_beta: bool,
) -> Result<Release, Vec<u8>> {
    let address = if is_beta {
        let tag = newest_tag(web, releases)?;
        [releases, b"/download/", &tag, b"/latest.json"].concat()
    } else {
        // not the API of GitHub, that only accepts some requests each hour
        [releases, b"/latest/download/latest.json"].concat()
    };
    let answer = web.read(&address).inspect_err(|error| {
        let text = [b"Updates: cannot download ", &address[..], b": ", error].concat();
        web.log(Level::Error, &text);
    })?;
    Release::parse(&answer).map_err(|error| not_usable(web, &address, error.as_bytes().to_vec()))
}

/// The tag of the newest version, pre-releases included: GitHub leaves them out of `latest`.
fn newest_tag(web: &mut dyn Web, releases: &[u8]) -> Result<Vec<u8>, Vec<u8>> {
    let list = github_api(releases).unwrap_or_else(|| releases.to_vec());
    let list = [&list, &b"?per_page=100"[..]].concat();
    let tag = web.read(&list).and_then(|answer| {
        newest(&answer).ok_or_else(|| b"no version in the list of releases".to_vec())
    });
    tag.map_err(|error| not_usable(web, &list, error))
}

fn not_usable(web: &mut dyn Web, address: &[u8], error: Vec<u8>) -> Vec<u8> {
    let text = [b"Updates: ", address, b" is not usable: ", &error].concat();
    web.log(Level::Error, &text);
    error
}

/// A theme that can be installed
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Theme {
    pub name: Vec<u8>,
    pub address: Vec<u8>,
    pub author: Vec<u8>,
    pub date: Vec<u8>,
    pub image: Vec<u8>,
    pub up_to_date: i32,
    /// In megabytes
    pub size: i32,
}

/// A number is accepted too.
fn loose_text(value: View) -> Vec<u8> {
    let number = value.integer::<i64>().map(|number| number.to_string());
    number.map_or_else(|| value.text().to_vec(), String::into_bytes)
}

/// A number in a text is accepted too.
fn loose_integer(value: View) -> i32 {
    if value.is_text() {
        return to_integer(value.text());
    }
    value.integer().unwrap_or(0)
}

/// The list of the themes. `address`: where it comes from, for the images that are beside it.
pub fn themes(json: &[u8], address: &[u8]) -> Vec<Theme> {
    let Ok(json) = Json::parse(json) else {
        return Vec::new();
    };
    let theme = |item: View| {
        let image = loose_text(item.get("screenshot"));
        let is_whole = [&b"https://"[..], b"http://"].map(|start| image.starts_with(start));
        let is_whole = image.is_empty() || is_whole.contains(&true);
        Theme {
            name: loose_text(item.get("theme")),
            address: loose_text(item.get("theme_url")),
            author: loose_text(item.get("author")),
            date: loose_text(item.get("last_update")),
            image: if is_whole {
                image
            } else {
                [parent(address), b"/", &image].concat()
            },
            up_to_date: loose_integer(item.get("up_to_date")),
            size: loose_integer(item.get("size")),
        }
    };
    let list = View::root(&json).get("data");
    list.items().map(theme).collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::BTreeMap;

    #[derive(Default)]
    struct Fake {
        answers: BTreeMap<&'static str, &'static str>,
        moves: Vec<Moved>,
        asked: Vec<String>,
        log: Vec<String>,
    }

    fn string(text: &[u8]) -> String {
        String::from_utf8(text.to_vec()).unwrap()
    }

    impl Web for Fake {
        fn read(&mut self, address: &[u8]) -> Result<Vec<u8>, Vec<u8>> {
            let address = string(address);
            let answer = self.answers.get(&*address);
            let answer = answer.map(|answer| answer.as_bytes().to_vec());
            self.asked.push(address);
            answer.ok_or_else(|| b"404".to_vec())
        }

        fn save(
            &mut self,
            address: &[u8],
            _file: &[u8],
            moved: &mut dyn FnMut(Moved),
        ) -> Result<(), Vec<u8>> {
            self.moves.iter().for_each(|step| moved(*step));
            self.read(address).map(|_| ())
        }

        fn log(&mut self, _level: Level, text: &[u8]) {
            self.log.push(string(text));
        }
    }

    const RELEASES: &str = "https://github.com/me/es/releases";

    #[test]
    fn package_addresses() {
        let base = b"https://github.com/JyuHo/emulationstation-re/releases";
        assert_eq!(
            package_url(base, b"stable", b"v4.0.0", b"es.zip"),
            b"https://github.com/JyuHo/emulationstation-re/releases/latest/download/es.zip"
        );
        assert_eq!(
            package_url(base, b"beta", b"v4.0.1-beta.2", b"es.zip"),
            b"https://github.com/JyuHo/emulationstation-re/releases/download/v4.0.1-beta.2/es.zip"
        );
        assert_eq!(
            package_url(b"base///", b"stable", b"v4.0.0", b"a"),
            b"base/latest/download/a"
        );
        assert_eq!(
            package_url(b"base//", b"other", b"v4.0.0", b"a"),
            b"base/latest/download/a"
        );
        assert_eq!(package_url(b"///", b"beta", b"", b"a"), b"/download//a");
        assert_eq!(package_url(b"", b"beta", b"v1", b"f"), b"/download/v1/f");
    }

    #[test]
    fn channels() {
        let mut web = Fake::default();
        web.answers.insert(
            "https://github.com/me/es/releases/latest/download/latest.json",
            r#"{"format":1,"version":"3.5.1"}"#,
        );
        web.answers.insert(
            "https://api.github.com/repos/me/es/releases?per_page=100",
            r#"[{"tag_name":"v3.5.1"},{"tag_name":"v4.0.0-beta.2"}]"#,
        );
        web.answers.insert(
            "https://github.com/me/es/releases/download/v4.0.0-beta.2/latest.json",
            r#"{"format":1,"version":"4.0.0-beta.2"}"#,
        );
        for (is_beta, version) in [(false, "3.5.1"), (true, "4.0.0-beta.2")] {
            let found = latest_release(&mut web, RELEASES.as_bytes(), is_beta);
            assert_eq!(string(&found.unwrap().version), version);
        }
        assert!(web.log.is_empty());
    }

    #[test]
    fn channels_without_answer() {
        let mut web = Fake::default();
        let of = |web: &mut Fake, is_beta| {
            string(&latest_release(web, RELEASES.as_bytes(), is_beta).unwrap_err())
        };
        assert_eq!(of(&mut web, false), "404");
        assert_eq!(of(&mut web, true), "404");
        web.answers.insert(
            "https://api.github.com/repos/me/es/releases?per_page=100",
            "[]",
        );
        assert_eq!(of(&mut web, true), "no version in the list of releases");
        web.answers.insert(
            "https://github.com/me/es/releases/latest/download/latest.json",
            r#"{"format":2}"#,
        );
        assert_eq!(of(&mut web, false), "unknown format");
        assert_eq!(web.asked.len(), 4);
        let start = "Updates: https://api.github.com/repos/me/es/releases?per_page=100";
        assert_eq!(
            web.log[1..],
            [
                format!("{start} is not usable: 404"),
                format!("{start} is not usable: no version in the list of releases"),
                format!(
                    "Updates: {RELEASES}/latest/download/latest.json is not usable: unknown format"
                ),
            ]
        );
    }

    #[test]
    fn repositories() {
        let mut web = Fake::default();
        let address = b"https://github.com/a/theme";
        assert_eq!(default_branch(&mut web, address), b"master");
        assert_eq!(
            default_branch(&mut web, b"https://gitlab.com/a/b"),
            b"master"
        );
        assert_eq!(web.asked, ["https://api.github.com/repos/a/theme"]);
        web.answers.insert(
            "https://api.github.com/repos/a/theme",
            r#"{"default_branch":"main","size":2,"parent":{"default_branch":"x"}}"#,
        );
        web.answers
            .insert("https://github.com/a/theme/archive/main.zip", "");
        assert_eq!(default_branch(&mut web, address), b"main");

        // the server does not tell the size: GitHub says 2 KB
        web.moves = [-1, 0, 512, 520, 1024, 4096]
            .map(|position| Moved {
                percent: -1,
                position,
            })
            .to_vec();
        let mut seen = Vec::new();
        let what = Download {
            address,
            file: b"/x.zip",
            label: b"Get x",
            size: 0,
        };
        let mut report = |text: &[u8]| seen.push(string(text));
        assert!(save_repository(&mut web, b"main", what, &mut report));
        assert!(!save_repository(&mut web, b"other", what, &mut |_| ()));
        assert_eq!(
            seen,
            [
                "Get x",
                "Get x >>> 25 %",
                "Get x >>> 50 %",
                "Get x >>> 100 %"
            ]
        );
    }

    #[test]
    fn progress_of_the_server() {
        let mut web = Fake::default();
        let step = |percent| Moved {
            percent,
            position: 5,
        };
        web.moves = [-1, 0, 0, 7, 7, 100].map(step).to_vec();
        let what = Download {
            address: b"x",
            file: b"",
            label: b"",
            size: 0,
        };
        let mut seen = Vec::new();
        let result = what.save(&mut web, &mut |text| seen.push(string(text)));
        assert_eq!(result, Err(b"404".to_vec()));
        assert_eq!(seen, ["", " >>> 0 %", " >>> 7 %", " >>> 100 %"]);
    }

    #[test]
    fn list_of_the_themes() {
        let json = br#"{"data":[
            {"theme":"a","theme_url":"https://github.com/x/a","author":5,"size":"12","up_to_date":1,"screenshot":"img/a.png"},
            {"theme":"b","screenshot":"http://x/b.png","size":3.5},
            {}, 4]}"#;
        let list = themes(json, b"https://a.org/list/themes.json");
        assert_eq!(list.len(), 4);
        assert_eq!((list[0].size, list[0].up_to_date), (12, 1));
        assert_eq!(list[0].author, b"5");
        assert_eq!(list[0].image, b"https://a.org/list/img/a.png");
        assert_eq!(
            (list[1].image.as_slice(), list[1].size),
            (&b"http://x/b.png"[..], 0)
        );
        assert_eq!(list[2], Theme::default());
        assert!(themes(b"[]", b"").is_empty() && themes(b"x", b"").is_empty());
    }
}
