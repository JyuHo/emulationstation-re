use super::*;
use crate::scraper_host::fake::{Answer, FakeHost};
use crate::scraper_medias::Progress;

/// A game on a disc, whose file has no MD5 yet
struct File<'a>(&'a FakeHost);

impl GameFile for File<'_> {
    fn is_list(&self) -> bool {
        false
    }
    fn first_of_list(&self) -> Option<Vec<u8>> {
        None
    }
    fn md5(&self, _path: &[u8], is_in_archive: bool) -> Vec<u8> {
        format!("abc{is_in_archive}").into_bytes()
    }
    fn keep_md5(&self, md5: &[u8]) {
        self.0.log(Level::Info, md5);
    }
}

fn answers(list: &[(i32, &'static str)]) -> Vec<Answer> {
    let answer = |&(status, body): &(i32, &'static str)| Answer {
        status,
        body,
        headers: &[],
    };
    list.iter().map(answer).collect()
}

/// What a search gave: its end, the results, and what was asked and logged.
struct Report {
    end: String,
    found: Vec<String>,
    events: Vec<String>,
}

fn search(sites: &Sites, host: &FakeHost, kind: Kind, path: &[u8], is_manual: bool) -> Report {
    let platform = match kind {
        Kind::Steam | Kind::SteamGridDb => Platform::Pc,
        Kind::ArcadeDb => Platform::Arcade,
        _ => Platform::Amiga,
    };
    let query = Query {
        is_manual,
        typed: b"",
        path,
        display_name: b"Game (USA)",
        name: b"The Game",
        stored_name: b"The Game",
        md5: b"",
        crc: b"12",
        platforms: &[platform as u32],
        file: &File(host),
    };
    let mut found = Vec::new();
    let end = match sites.search(kind, &query) {
        Err(error) => format!("refused {}", String::from_utf8_lossy(&error)),
        Ok(mut search) => {
            while *search.update() == Progress::Goes {
                host.sleep(100);
            }
            for result in search.found() {
                let fields = result.fields.iter().map(|(id, text)| (*id, &text[..]));
                let medias = result.medias.iter().map(|(id, url, _)| (*id, &url[..]));
                let texts = fields
                    .chain(medias)
                    .map(|(id, text)| format!("{id:?}={}", String::from_utf8_lossy(text)));
                let keeps = if result.keeps_game { "keeps, " } else { "" };
                found.push(format!("{keeps}{}", texts.collect::<Vec<_>>().join("|")));
            }
            match search.progress() {
                Progress::Failed(status, text) => {
                    format!("{status} {}", String::from_utf8_lossy(text))
                }
                _ => "ended".into(),
            }
        }
    };
    Report {
        end,
        found,
        events: host.take_events(),
    }
}

#[test]
fn games_that_a_site_knows() {
    let has = |kind, platform: Platform| supports(kind, b"mame", &[platform as u32]);
    assert!(has(Kind::ArcadeDb, Platform::Arcade) && !has(Kind::ArcadeDb, Platform::Amiga));
    assert!(has(Kind::Steam, Platform::Pc) && has(Kind::SteamGridDb, Platform::Moonlight));
    for kind in [Kind::ScreenScraper, Kind::GamesDb, Kind::HfsDb, Kind::Igdb] {
        assert!(has(kind, Platform::Amiga) && !has(kind, Platform::Unknown));
    }
}

#[test]
fn the_key_of_igdb_lasts_half_an_hour() {
    const GAMES: &str = r#"[{"name":"The Game","summary":"A game"}]"#;
    let token = (200, r#"{"access_token":"key"}"#);
    let list = answers(&[token, (200, GAMES), (200, GAMES), token, (200, GAMES)]);
    let mut host = FakeHost::new("sites-igdb", &[], &list);
    host.texts.insert("IGDBClientID", "me");
    host.texts.insert("IGDBSecret", "secret");
    let sites = Sites::new(&host);
    let asks = |minutes: u32| {
        host.sleep(minutes * 60 * 1000);
        let report = search(&sites, &host, Kind::Igdb, b"/roms/Game.adf", false);
        assert_eq!(report.end, "ended");
        assert!(report.found[0].starts_with("Name=The Game"));
        let asks = report.events.iter();
        asks.filter(|event| event.starts_with("get")).count()
    };
    assert_eq!([asks(0), asks(29), asks(31)], [2, 1, 2]);
}

#[test]
fn without_an_account() {
    let host = FakeHost::new("sites-account", &[], &[]);
    let sites = Sites::new(&host);
    for kind in [Kind::Igdb, Kind::SteamGridDb] {
        let file = b"/roms/Game.adf";
        let report = search(&sites, &host, kind, file, false);
        assert_eq!(report.end, "refused [INVALID CREDENTIALS]");
        let report = search(&sites, &host, kind, file, true);
        assert_eq!((&report.end[..], report.found.len()), ("ended", 0));
        assert!(report.events.is_empty());
    }
}

#[test]
fn files_of_screen_scraper() {
    let list = [
        (200, "<html><body>The site is closed</body></html>"),
        (200, "No game"),
        (
            200,
            r#"<Data><ssuser><maxthreads>3</maxthreads></ssuser></Data>"#,
        ),
        (403, "Closed<br>for now"),
    ];
    let host = FakeHost::new("sites-files", &[], &answers(&list));
    let file = host.file("Game.adf");
    std::fs::write(&file, "game").unwrap();
    let path = file.as_bytes();
    let sites = Sites::new(&host);
    let report = search(&sites, &host, Kind::ScreenScraper, path, false);
    assert_eq!(report.end, "200 The site is closed");
    assert_eq!(report.events[0], "Info abctrue");
    let address = &report.events[1];
    let expected = "&romnom=Game.adf&romtype=rom&md5=ABCTRUE&crc=12&romtaille=4&systemeid=64";
    assert!(address.ends_with(expected), "{address}");
    let report = search(&sites, &host, Kind::ScreenScraper, path, false);
    assert_eq!((&report.end[..], report.found.len()), ("ended", 0));
    let line = "Warning ScreenScraperRequest - Error parsing XML.\n";
    assert!(report.events.iter().any(|event| event.starts_with(line)));
    assert_eq!(sites.threads(Kind::ScreenScraper), Ok(3));
    let error = sites.threads(Kind::ScreenScraper).unwrap_err();
    assert_eq!(String::from_utf8_lossy(&error), "Closed\r\nfor now");
}

#[test]
fn names_of_the_games_db() {
    const GAMES: &str = r#"{"data":{"count":1,"games":[{"id":7,"game_title":"The Game","platform":1,"genres":[1]}]},
        "include":{"boxart":{"base_url":{"thumb":"http://b/"},"data":{"7":[{"type":"boxart","side":"front","filename":"f.jpg"}]}}}}"#;
    let genres = (200, r#"{"data":{"genres":{"1":{"id":1,"name":"Action"}}}}"#);
    let developers = (200, r#"{"data":{"developers":{"1":{"id":1,"name":"Us"}}}}"#);
    let refusal = (
        401,
        r#"{"code":401,"status":"Invalid API key was supplied"}"#,
    );
    let list = [
        developers,
        (500, "Closed"), // the publishers
        genres,
        (200, GAMES),
        (200, "{}"),
    ];
    let list = [&list[..], &[(500, "Closed"), refusal]].concat();
    let mut host = FakeHost::new("sites-names", &[], &answers(&list));
    host.texts.insert("ScrapperImageSrc", "box-2D");
    host.cache = host.file("cache");
    let sites = Sites::new(&host);
    let report = search(&sites, &host, Kind::GamesDb, b"/roms/Game.adf", false);
    assert_eq!((&report.end[..], report.found.len()), ("ended", 1));
    let asks = report
        .events
        .iter()
        .filter(|event| event.starts_with("get"));
    assert_eq!(asks.count(), 5); // the names, the games and their pictures
    let has = |start: &str| report.events.iter().any(|event| event.starts_with(start));
    assert!(has("Error Resource request for "));
    assert!(!report
        .events
        .iter()
        .any(|event| event.contains("no support")));
    // only the names that are missing are asked again
    let report = search(&sites, &host, Kind::GamesDb, b"/roms/Game.adf", false);
    assert_eq!(report.end, "401 [API KEY REFUSED]");
    let files = std::fs::read_dir(host.folder.join("cache/scrapers")).unwrap();
    assert_eq!(files.count(), 2);
}

#[test]
fn pictures_of_steam_grid() {
    const PICTURE: &str = r#"{"data":[{"url":"https://cdn2.steamgriddb.com/a.png"}]}"#;
    let game = (200, r#"{"data":{"id":5,"name":"Portal"}}"#);
    let list = [
        game,
        (200, "{}"), // the search by name, that is not needed
        (200, PICTURE),
        (404, ""),
        (500, ""),
        (401, "{}"),
        (401, "{}"),
    ];
    let fan_art = [("ScrapeFanart", 1)];
    let mut host = FakeHost::new("sites-grid", &fan_art, &answers(&list));
    host.texts.insert("SteamGridDBAPIKey", "key");
    host.texts.insert("ScrapperImageSrc", "box-2D");
    host.texts.insert("ScrapperLogoSrc", "wheel");
    let sites = Sites::new(&host);
    let report = search(&sites, &host, Kind::SteamGridDb, b"/roms/620.steam", true);
    assert_eq!(report.end, "ended");
    let expected = "keeps, Name=Portal|Image=https://cdn2.steamgriddb.com/a.png";
    assert_eq!(report.found, [expected]);
    let line = "Warning SteamGridDB: no picture for steam/620, status 500";
    assert!(report.events.iter().any(|event| event == line));
    let report = search(&sites, &host, Kind::SteamGridDb, b"/roms/620.steam", true);
    assert_eq!(report.end, "401 [INVALID CREDENTIALS]");
}

#[test]
fn a_name_that_the_player_typed() {
    let list = answers(&[(200, "{}"); 8]);
    let host = FakeHost::new("sites-typed", &[], &list);
    let sites = Sites::new(&host);
    let platforms = [Platform::Amiga as u32, Platform::Unknown as u32];
    let asked = |typed: &str| {
        let query = Query {
            is_manual: true,
            typed: typed.as_bytes(),
            path: b"/roms/Game.adf",
            display_name: b"Mine (USA)",
            name: b"Mine",
            stored_name: b"Mine",
            md5: b"",
            crc: b"",
            platforms: &platforms,
            file: &File(&host),
        };
        drop(sites.search(Kind::GamesDb, &query).unwrap());
        host.take_events()
    };
    let has = |events: &[String], text: &str| events.iter().any(|event| event.contains(text));
    let by_file = asked("");
    assert!(has(&by_file, "name=Mine"), "{by_file:?}");
    assert!(!has(&by_file, "USA"));
    assert!(has(&by_file, "no support for platform"));
    let by_name = asked("Other");
    assert!(
        has(&by_name, "name=Other") && !has(&by_name, "Mine"),
        "{by_name:?}"
    );
    assert!(!has(&asked("id:42"), "no support for platform"));
}
