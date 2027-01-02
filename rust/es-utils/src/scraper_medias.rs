//! The medias of a game: the ones that are missing are downloaded one after the other.

use crate::disk::to_path;
use crate::files;
use crate::host::{Level, Request, Sent};
use crate::metadata::Id;
use crate::path;
use crate::scraper_host::Host;
use crate::scraper_requests::{
    finished_path, is_resized, media_request, place, resize_size, save_path, Asked, Step, Tries,
};
use crate::text::remove_html_tags;
use std::collections::VecDeque;

/// A media that a site has for a game.
pub struct Media<'a> {
    pub id: Id,
    /// Nothing if there is nothing to do
    pub url: &'a [u8],
    /// The extension of the file, or nothing to have the one of the address
    pub format: &'a [u8],
    /// The file that the game already has
    pub current: &'a [u8],
}

/// Where the medias of a game go.
pub struct Game<'a> {
    /// The folder of its system
    pub root: &'a [u8],
    pub path: &'a [u8],
}

/// Gives the file of a media that is settled, or nothing if the site had none.
pub type Give<'a> = &'a mut dyn FnMut(Id, &[u8]);

#[derive(Debug, PartialEq, Eq)]
pub enum Progress {
    Goes,
    Ended,
    /// The status of the site, and what it said
    Failed(i32, Vec<u8>),
}

struct Planned {
    id: Id,
    url: Vec<u8>,
    path: Vec<u8>,
}

struct Download<'a> {
    host: &'a dyn Host,
    url: Vec<u8>,
    headers: Vec<Vec<u8>>,
    file: Vec<u8>,
    /// The largest sizes
    size: (i32, i32),
    tries: Tries,
    sent: Option<Box<dyn Sent + 'a>>,
}

impl<'a> Download<'a> {
    fn new(host: &'a dyn Host, planned: &Planned, size: (i32, i32)) -> Self {
        let request = media_request(&planned.url, &planned.path, size.0, size.1);
        let mut download = Download {
            host,
            url: request.url,
            headers: request.referer.into_iter().collect(),
            file: planned.path.clone(),
            size,
            tries: Tries::new(Asked::Media),
            sent: None,
        };
        download.send();
        download
    }

    fn send(&mut self) {
        self.sent = None; // before the new one: they write the same file
        self.sent = Some(self.host.send(&Request {
            address: &self.url,
            file: &self.file,
            headers: self.headers.clone(),
            content: b"",
            is_verified: false,
            is_compressed: false,
            is_quiet: false,
        }));
    }

    fn update(&mut self) -> Progress {
        match self.tries.wait(self.host.now()) {
            Step::AskAgain => {
                let line = b"REQ_429_TOOMANYREQUESTS : Retrying";
                self.host.log(Level::Debug, line);
                self.send();
                return Progress::Goes;
            }
            Step::Look => {}
            _ => return Progress::Goes,
        }
        let Some(sent) = &self.sent else {
            return Progress::Ended;
        };
        let status = sent.status();
        let retry_after = sent.header(b"Retry-After");
        match self.tries.next(self.host.now(), status, &retry_after) {
            Step::Read => {
                let content_type = sent.header(b"Content-Type");
                self.finish(&content_type);
                Progress::Ended
            }
            Step::Leave => Progress::Ended,
            Step::Fail => Progress::Failed(status, remove_html_tags(&sent.error())),
            _ => Progress::Goes,
        }
    }

    /// Gives the file the extension of what the site sent, and makes a large picture smaller.
    fn finish(&mut self, content_type: &[u8]) {
        if let Some(path) = finished_path(&self.file, content_type) {
            let disk = self.host.disk();
            if disk.rename(&self.file, &path, true).is_ok() {
                self.file = path;
            }
        }
        if is_resized(&self.file) {
            self.host.resize(&self.file, self.size.0, self.size.1);
        }
    }

    fn has_file(&self) -> bool {
        let file = path::generic(&self.file);
        files::info(to_path(&file)).is_ok_and(|info| info.size > 0)
    }
}

pub struct Medias<'a> {
    host: &'a dyn Host,
    /// The first one is under way
    left: VecDeque<Planned>,
    download: Option<Download<'a>>,
    label: &'static str,
}

impl<'a> Medias<'a> {
    /// Gives the files that are already there, and starts the first download. `replaces`: this search can
    /// replace them, if the player wants it too.
    pub fn new(
        host: &'a dyn Host,
        game: &Game,
        medias: &[Media],
        replaces: bool,
        give: Give,
    ) -> Self {
        let replaces = replaces && host.is_on("ScrapeOverWrite");
        let disk = host.disk();
        let mut left = VecDeque::new();
        for media in medias.iter().filter(|media| !media.url.is_empty()) {
            if !replaces && disk.has(media.current) {
                give(media.id, media.current);
                continue;
            }
            let extension = if media.format.is_empty() {
                path::extension(media.url, true)
            } else {
                media.format
            };
            let (folder, path) = save_path(game.root, game.path, media.id, extension);
            if !disk.has(&folder) {
                let _ = disk.create_folder(&folder); // the download says what is wrong
            }
            if !replaces && disk.has(&path) {
                give(media.id, &path);
            } else {
                left.push_back(Planned {
                    id: media.id,
                    url: media.url.to_vec(),
                    path,
                });
            }
        }
        let mut medias = Medias {
            host,
            left,
            download: None,
            label: "",
        };
        medias.start();
        medias
    }

    /// Starts the first download that is left.
    fn start(&mut self) {
        self.download = self.left.front().map(|planned| {
            let most = |name| self.host.number(name);
            let (width, height) = (most("ScraperResizeWidth"), most("ScraperResizeHeight"));
            let pieces: [&[u8]; 4] = [b"MDResolveHandle : ", &planned.url, b" -> ", &planned.path];
            self.host.log(Level::Debug, &pieces.concat());
            self.label = place(planned.id).label;
            Download::new(self.host, planned, resize_size(planned.id, width, height))
        });
    }

    /// What is downloaded, for the player.
    pub fn label(&self) -> &'static str {
        self.label
    }

    pub fn update(&mut self, give: Give) -> Progress {
        let Some(download) = &mut self.download else {
            return Progress::Ended;
        };
        match download.update() {
            Progress::Ended => {}
            other => return other,
        }
        let file: &[u8] = if download.has_file() {
            &download.file
        } else {
            b""
        };
        if let Some(planned) = self.left.pop_front() {
            give(planned.id, file);
        }
        self.start();
        if self.download.is_some() {
            Progress::Goes
        } else {
            Progress::Ended
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::scraper_host::fake::{Answer, FakeHost};
    use std::fs;
    use std::sync::atomic::Ordering;

    fn answer(status: i32, body: &'static str) -> Answer {
        Answer {
            status,
            body,
            headers: &[],
        }
    }

    fn media<'a>(id: Id, url: &'a str, format: &'a str, current: &'a str) -> Media<'a> {
        Media {
            id,
            url: url.as_bytes(),
            format: format.as_bytes(),
            current: current.as_bytes(),
        }
    }

    /// Downloads the medias of a game, and notes what is given between the events of ES.
    fn follow(host: &FakeHost, medias: &[Media], replaces: bool) -> (Progress, Vec<String>) {
        let root = host.folder.to_str().unwrap();
        let game = Game {
            root: root.as_bytes(),
            path: b"/roms/Game (USA).zip",
        };
        let mut given = Vec::new();
        let mut give = |id: Id, file: &[u8]| {
            let file = String::from_utf8_lossy(file).replace(root, "~");
            given.push(format!("{} = {file}", place(id).suffix));
        };
        let mut medias = Medias::new(host, &game, medias, replaces, &mut give);
        let mut end = Progress::Goes;
        for _ in 0..100 {
            end = medias.update(&mut give);
            if end != Progress::Goes {
                break;
            }
            host.clock.fetch_add(1000, Ordering::Relaxed);
        }
        assert!(medias.update(&mut give) != Progress::Goes);
        (end, given)
    }

    #[test]
    fn one_after_the_other() {
        let jpeg = Answer {
            headers: &[("Content-Type", "image/jpeg")],
            ..answer(200, "jpeg")
        };
        let answers = [jpeg, answer(200, "film"), answer(404, ""), answer(200, "")];
        let sizes = [("ScraperResizeWidth", 400), ("ScraperResizeHeight", 300)];
        let host = FakeHost::new("medias-order", &sizes, &answers);
        let medias = [
            media(Id::Image, "http://a/1.png", "", ""),
            media(Id::Marquee, "", "", ""),
            media(Id::Video, "http://a/2", ".mp4", ""),
            media(Id::Manual, "http://a/3.pdf", "", ""),
            media(Id::Map, "http://a/4.png", "", ""),
        ];
        let (end, given) = follow(&host, &medias, true);
        assert_eq!(end, Progress::Ended);
        assert_eq!(
            given,
            [
                "image = ~/images/Game (USA)-image.jpg",
                "video = ~/videos/Game (USA)-video.mp4",
                "manual = ",
                "map = "
            ]
        );
        assert_eq!(
            host.take_events(),
            [
                "Debug MDResolveHandle : http://a/1.png -> ~/images/Game (USA)-image.png",
                "get http://a/1.png",
                "resize ~/images/Game (USA)-image.jpg 400x300",
                "Debug MDResolveHandle : http://a/2 -> ~/videos/Game (USA)-video.mp4",
                "get http://a/2",
                "closed",
                "Debug MDResolveHandle : http://a/3.pdf -> ~/manuals/Game (USA)-manual.pdf",
                "get http://a/3.pdf",
                "closed",
                "Debug MDResolveHandle : http://a/4.png -> ~/images/Game (USA)-map.png",
                "get http://a/4.png",
                "closed",
                "closed"
            ]
        );
        let name = |kind: &str| host.folder.join(format!("images/Game (USA)-image.{kind}"));
        assert!(!name("png").exists());
        assert_eq!(fs::read(name("jpg")).unwrap(), b"jpeg");
    }

    /// `ScreenScraper` only gives its medias to its own pages: the second try says the same as the first one.
    #[test]
    fn second_try() {
        let busy = Answer {
            headers: &[("Retry-After", "3")],
            ..answer(429, "busy")
        };
        let host = FakeHost::new("medias-try", &[], &[busy.clone(), answer(200, "map")]);
        let url = "http://screenscraper/medias/75/3/a.png";
        let (end, given) = follow(&host, &[media(Id::Map, url, "", "")], true);
        assert_eq!(end, Progress::Ended);
        assert_eq!(given, ["map = ~/images/Game (USA)-map.png"]);
        let get = "get http://screenscraper/medias/75/3/a.png [Referer: https://screenscraper/gameinfos.php?gameid=3&action=onglet&zone=gameinfosmedias]";
        assert_eq!(
            host.take_events()[1..],
            [
                get,
                "Debug REQ_429_TOOMANYREQUESTS : Retrying",
                "closed",
                get,
                "closed"
            ]
        );
        // the first look, the second one that is refused, then more than 3 seconds
        assert_eq!(host.clock.load(Ordering::Relaxed), 7000);

        let host = FakeHost::new("medias-busy", &[], &[busy.clone(), busy]);
        let (end, given) = follow(&host, &[media(Id::Map, url, "", "")], true);
        assert_eq!((end, &given[..]), (Progress::Ended, &["map = ".into()][..]));
    }

    #[test]
    fn errors() {
        let host = FakeHost::new("medias-error", &[], &[answer(403, "<b>No</b> way")]);
        let medias = [
            media(Id::Image, "http://a/1.png", "", ""),
            media(Id::Video, "http://a/2.mp4", "", ""),
        ];
        let game = Game {
            root: host.folder.to_str().unwrap().as_bytes(),
            path: b"a.zip",
        };
        let mut give = |_: Id, _: &[u8]| panic!("nothing was downloaded");
        let mut medias = Medias::new(&host, &game, &medias, true, &mut give);
        assert_eq!(medias.label(), "image");
        assert_eq!(medias.update(&mut give), Progress::Goes);
        let end = Progress::Failed(403, b"No way".to_vec());
        assert_eq!(medias.update(&mut give), end);
    }

    #[test]
    fn what_is_already_there() {
        let host = |name, setting| {
            let answers = [answer(200, "new"), answer(200, "new")];
            let host = FakeHost::new(name, &[("ScrapeOverWrite", setting)], &answers);
            fs::create_dir_all(host.folder.join("images")).unwrap();
            fs::write(host.folder.join("mine.png"), "mine").unwrap();
            fs::write(host.folder.join("images/Game (USA)-thumb.png"), "old").unwrap();
            host
        };
        let medias = |mine: &'static str| {
            [
                media(Id::Image, "http://a/1.png", "", mine),
                media(Id::Thumbnail, "http://a/2.png", "", "/gone.png"),
            ]
        };
        let (kept, replaced) = (
            [
                "image = ~/mine.png",
                "thumb = ~/images/Game (USA)-thumb.png",
            ],
            [
                "image = ~/images/Game (USA)-image.png",
                "thumb = ~/images/Game (USA)-thumb.png",
            ],
        );
        for (name, setting, replaces) in [
            ("medias-kept", 0, false),
            ("medias-setting", 1, false),
            ("medias-search", 0, true),
            ("medias-replaced", 1, true),
        ] {
            let host = host(name, setting);
            let mine = host.folder.join("mine.png");
            let mine = mine.to_str().unwrap().to_owned().leak();
            let (end, given) = follow(&host, &medias(mine), replaces);
            assert_eq!(end, Progress::Ended);
            let is_replaced = setting == 1 && replaces;
            let (expected, thumb) = if is_replaced {
                (&replaced, "new")
            } else {
                (&kept, "old")
            };
            assert_eq!(&given[..], &expected[..], "{name}");
            let file = host.folder.join("images/Game (USA)-thumb.png");
            assert_eq!(fs::read(file).unwrap(), thumb.as_bytes());
            assert_eq!(host.take_events().is_empty(), !is_replaced);
        }
    }
}
