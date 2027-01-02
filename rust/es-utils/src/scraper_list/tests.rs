use super::*;
use crate::platforms::Platform;
use crate::scraper_host::fake::{Answer, FakeHost};
use crate::scraper_sites::GameFile;

/// Its games are `a`, `b`, `c`…
struct Roms<'a> {
    host: &'a FakeHost,
    count: usize,
    root: String,
}

impl Roms<'_> {
    fn note(&self, what: &str, game: usize, text: &[u8]) {
        let name = String::from_utf8(self.name(game)).unwrap();
        let text = String::from_utf8_lossy(text);
        self.host.log(
            Level::Info,
            format!("{what} {name} {text}").trim().as_bytes(),
        );
    }
}

impl Drop for Roms<'_> {
    fn drop(&mut self) {
        self.host.log(Level::Info, b"closed");
    }
}

struct File;

impl GameFile for File {
    fn is_list(&self) -> bool {
        false
    }
    fn first_of_list(&self) -> Option<Vec<u8>> {
        None
    }
    fn md5(&self, _path: &[u8], _is_in_archive: bool) -> Vec<u8> {
        Vec::new()
    }
    fn keep_md5(&self, _md5: &[u8]) {}
}

impl Games for Roms<'_> {
    fn count(&self) -> usize {
        self.count
    }
    fn name(&self, game: usize) -> Vec<u8> {
        vec![b'a' + game as u8]
    }
    fn query(&self, game: usize, ask: &mut dyn FnMut(&Query)) {
        let name = self.name(game);
        ask(&Query {
            is_manual: false,
            typed: b"",
            path: &[b"/roms/", &name[..], b".zip"].concat(),
            display_name: &name,
            name: &name,
            stored_name: &name,
            md5: b"",
            crc: b"",
            platforms: &[Platform::Arcade as u32],
            file: &File,
        });
    }
    fn root(&self, _game: usize) -> Vec<u8> {
        self.root.clone().into_bytes()
    }
    fn field(&self, _game: usize, _id: Id) -> Vec<u8> {
        Vec::new()
    }
    fn replaces(&self, _game: usize) -> bool {
        true
    }
    fn keep(&self, game: usize, found: &Found) {
        let fields = found.fields.iter().filter(|(id, text)| {
            matches!(id, Id::Name | Id::Image | Id::Thumbnail) && !text.is_empty()
        });
        let texts = fields.map(|(id, text)| {
            let text = String::from_utf8_lossy(text).replace(&self.root, "~");
            format!("{id:?}={text}")
        });
        let texts: Vec<_> = texts.collect();
        self.note("keep", game, texts.join("|").as_bytes());
    }
    fn keep_nothing(&self, game: usize) {
        self.note("nothing", game, b"");
    }
    fn show(&self, title: &[u8], game: &[u8], percent: i32) {
        let (title, game) = (
            String::from_utf8_lossy(title),
            String::from_utf8_lossy(game),
        );
        let line = format!("show {title}|{game}|{percent}");
        self.host.log(Level::Info, line.as_bytes());
    }
    fn fail(&self, text: &[u8]) {
        let line = [b"fail ".as_slice(), text].concat();
        self.host.log(Level::Info, &line);
    }
    fn end(&self, text: &[u8]) {
        let line = [b"end ".as_slice(), text].concat();
        self.host.log(Level::Info, &line);
    }
}

const fn answer(status: i32, body: &'static str) -> Answer {
    Answer {
        status,
        body,
        headers: &[],
    }
}

const PLAIN: Answer = answer(200, r#"{"release":4,"result":[{"title":"Plain"}]}"#);
const PICTURE: Answer = answer(
    200,
    r#"{"release":4,"result":[{"title":"Nice","url_image_ingame":"http://x/i.png"}]}"#,
);
const NONE: Answer = answer(200, r#"{"release":4,"result":[]}"#);

/// Scrapes a list, and gives the lines of the log that are not for the developers, or the error.
fn scrape(
    host: &FakeHost,
    kind: Kind,
    count: usize,
    is_stopped: bool,
) -> Result<Vec<String>, String> {
    let sites = Sites::new(host);
    let root = host.folder.to_str().unwrap().to_string();
    let games = Roms { host, count, root };
    let started = start_list(host, &sites, kind, Box::new(games));
    let list = started.map_err(|text| String::from_utf8(text).unwrap())?;
    list.run(&AtomicBool::new(is_stopped));
    let events = host.take_events().into_iter();
    let shown = events.filter_map(|line| line.strip_prefix("Info ").map(str::to_string));
    Ok(shown.filter(|line| !line.starts_with('[')).collect())
}

#[test]
fn a_whole_list() {
    let mut host = FakeHost::new(
        "list",
        &[],
        &[
            NONE,
            PLAIN,
            PICTURE,
            answer(500, "broken"),
            PLAIN,
            answer(200, "png"),
        ],
    );
    host.texts.insert("ScrapperImageSrc", "ss");
    let shown = scrape(&host, Kind::ArcadeDb, 5, false).unwrap();
    let expected = [
        "show \u{F03E} [SCRAPING] 1/5|a|16",
        "show \u{F03E} [SCRAPING] 1/5|b|16",
        "show \u{F03E} [SCRAPING] 1/5|c|16",
        "show \u{F03E} [SCRAPING] 1/5|d|16",
        "nothing a",
        "show \u{F03E} [SCRAPING] 2/5|e|33",
        "keep b Name=Plain",
        "keep c Name=Nice|Image=~/images/c-image.png",
        "keep e Name=Plain",
        "end \u{F03E} [SCRAPING FINISHED]. [UPDATE GAMELISTS TO APPLY CHANGES.]",
        "closed",
    ];
    assert_eq!(shown, expected);
}

#[test]
fn the_log_of_a_list() {
    let host = FakeHost::new("list-log", &[], &[PLAIN]);
    let sites = Sites::new(&host);
    let games = Roms {
        host: &host,
        count: 1,
        root: String::new(),
    };
    let list = start_list(&host, &sites, Kind::ArcadeDb, Box::new(games)).unwrap();
    list.run(&AtomicBool::new(false));
    let events = host.take_events();
    let threads = events
        .iter()
        .filter(|line| line.contains("[Thread") || line.contains("Threaded"));
    let expected = [
        "Info [Thread 0] ProcessNextGame : a",
        "Info [Thread 0] ThreadedScraper::SearchResponse : 200 done",
        "Debug ThreadedScraper::acceptResult >>",
        "Debug ThreadedScraper::acceptResult <<",
        "Debug ThreadedScraper::finished",
    ];
    assert!(threads.eq(&expected), "{events:?}");
    assert_eq!(host.now(), 10, "the thread rests between two looks");
}

#[test]
fn what_ends_a_list() {
    // a site that refuses everything
    let host = FakeHost::new("list-refused", &[], &[answer(403, "<b>no</b>"), PLAIN]);
    let shown = scrape(&host, Kind::ArcadeDb, 2, false).unwrap();
    assert_eq!(shown[2..], ["fail [SCRAPE FAILED] : no", "closed"]);

    // the player
    let host = FakeHost::new("list-stopped", &[], &[PLAIN]);
    let shown = scrape(&host, Kind::ArcadeDb, 1, true).unwrap();
    assert!(
        shown[1].starts_with("end ") && shown.len() == 3,
        "{shown:?}"
    );

    // a site that wants an account, for the first game
    let host = FakeHost::new("list-account", &[], &[]);
    let error = scrape(&host, Kind::SteamGridDb, 1, false).unwrap_err();
    assert!(error.starts_with("[AN ERROR OCCURRED] :\r\n["), "{error}");
    assert!(host.take_events().contains(&"Info closed".to_string()));
}
