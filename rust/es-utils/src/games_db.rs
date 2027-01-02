//! The answers of `TheGamesDB`. A field that is missing or wrong is left out, and the others are kept.

use crate::genre::Genres;
use crate::json::Json;
use crate::json_view::View;
use crate::metadata::{without_spaces, Id};
use crate::path;
use crate::scraper_result::{DateHost, Field};
use crate::text::until_zero;
use std::borrow::Cow;
use std::collections::HashMap;

/// The address of the API of TheGamesDB.
pub const API_BASE: &str = "https://api.thegamesdb.net/v1";

/// The fields asked with a search, and the boxart pictures.
const SEARCH_FIELDS: &[u8] = b"&fields=players,publishers,genres,overview,last_updated,rating,platform,coop,youtube,os,processor,ram,hdd,video,sound,alternates&include=boxart&";

fn url_encode(value: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    crate::http::encode(value, |piece| out.extend_from_slice(piece));
    out
}

/// The cache files of the names, their endpoint and their kind.
pub struct Resource {
    pub kind: Kind,
    pub file: &'static str,
    pub endpoint: &'static str,
}

pub const RESOURCES: [Resource; 3] = [
    Resource {
        kind: Kind::Developers,
        file: "gamesdb_developers.json",
        endpoint: "/Developers",
    },
    Resource {
        kind: Kind::Publishers,
        file: "gamesdb_publishers.json",
        endpoint: "/Publishers",
    },
    Resource {
        kind: Kind::Genres,
        file: "gamesdb_genres.json",
        endpoint: "/Genres",
    },
];

/// How long the scraper waits for the cache files to come, in milliseconds.
pub const RESOURCE_MAX_WAIT_MS: i32 = 90_000;
/// How often it looks at their requests.
pub const RESOURCE_POLL_MS: i32 = 500;

/// The number of times it looks, before giving up.
pub fn resource_wait_iterations() -> i32 {
    RESOURCE_MAX_WAIT_MS / RESOURCE_POLL_MS
}

/// The folder where the names are kept, under the cache folder of ES.
pub fn resources_dir(cache: &[u8]) -> Vec<u8> {
    let path = [cache, b"/scrapers"].concat();
    path::generic(&path).into_owned()
}

/// The request for a list of names.
pub fn resource_url(endpoint: &[u8], api_key: &[u8]) -> Vec<u8> {
    let mut url = API_BASE.as_bytes().to_vec();
    url.extend(endpoint);
    url.extend(b"?apikey=");
    url.extend(url_encode(api_key));
    url
}

/// The request for the pictures of a game.
pub fn images_url(api_key: &[u8], game_id: i32) -> Vec<u8> {
    let game = game_id.to_string();
    let mut url = API_BASE.as_bytes().to_vec();
    url.extend(b"/Games/Images?apikey=");
    url.extend(api_key);
    url.extend(b"&games_id=");
    url.extend(game.as_bytes());
    url
}

/// What a search asks: a game by its number, or games by name.
#[derive(Debug, PartialEq, Eq)]
pub struct SearchRequest {
    pub url: Vec<u8>,
    /// True when the name was `id:<number>`: no platform filter and no list request.
    pub is_by_id: bool,
}

/// Builds the request for a search. `platforms` are the numbers of all the platforms of the system,
/// empty when it has none: the empty ones are left out, but the filter is kept.
pub fn search_request(
    api_key: &[u8],
    name_override: &[u8],
    clean_name: &[u8],
    platforms: &[&[u8]],
) -> SearchRequest {
    let is_by_id = name_override.starts_with(b"id:");
    let mut url = API_BASE.as_bytes().to_vec();
    if is_by_id {
        url.extend(b"/Games/ByGameID?apikey=");
        url.extend(api_key);
        url.extend(SEARCH_FIELDS);
        url.extend(b"id=");
        url.extend(url_encode(&name_override[3..]));
    } else {
        let name = if name_override.is_empty() {
            clean_name
        } else {
            name_override
        };
        url.extend(b"/Games/ByGameName?apikey=");
        url.extend(api_key);
        url.extend(SEARCH_FIELDS);
        url.extend(b"name=");
        url.extend(url_encode(name));
        if !platforms.is_empty() {
            url.extend(b"&filter%5Bplatform%5D=");
            let mut first = true;
            for numbers in platforms {
                if numbers.is_empty() {
                    continue;
                }
                if !first {
                    url.push(b',');
                }
                url.extend(url_encode(numbers));
                first = false;
            }
        }
    }
    SearchRequest { url, is_by_id }
}

/// The requests for the pictures of the games of an answer: each game and the address of its pictures.
pub fn dependencies(json: &[u8], api_key: &[u8]) -> Vec<(Vec<u8>, Vec<u8>)> {
    ids(json)
        .into_iter()
        .map(|id| (id.to_string().into_bytes(), images_url(api_key, id)))
        .collect()
}

/// What an answer names with numbers
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    Developers,
    Publishers,
    Genres,
}

/// The names that the site gives apart from the games
#[derive(Default)]
pub struct Names {
    lists: [HashMap<i32, Vec<u8>>; 3],
}

impl Names {
    /// Adds the names of an answer. Fails when there is none.
    pub fn read(&mut self, kind: Kind, json: &[u8]) -> Result<(), &'static str> {
        const NOTHING: &str = "The answer has no names.";
        let json = Json::parse(json)?;
        let field = ["developers", "publishers", "genres"][kind as usize];
        let entries = View::root(&json).get("data").get(field);
        let names = entries.fields().filter_map(|entry| {
            let name = entry.get("name");
            let id = entry.get("id").integer().filter(|_| name.is_text())?;
            Some((id, until_zero(name.text()).to_vec()))
        });
        let list = &mut self.lists[kind as usize];
        list.extend(names);
        if list.is_empty() {
            Err(NOTHING)
        } else {
            Ok(())
        }
    }

    pub fn is_complete(&self) -> bool {
        self.lists.iter().all(|list| !list.is_empty())
    }

    /// The names of these numbers. The unknown ones are left out.
    fn join(&self, kind: Kind, ids: View) -> Vec<u8> {
        let list = &self.lists[kind as usize];
        let names = ids.items().filter_map(|id| list.get(&id.integer()?));
        names
            .map(Vec::as_slice)
            .collect::<Vec<_>>()
            .join(&b", "[..])
    }
}

/// What is wrong with an answer that should have games
#[derive(Debug, PartialEq)]
pub enum Problem {
    Unreadable(&'static str),
    NoGames,
    NoCovers,
}

#[derive(Debug, Default, PartialEq)]
pub struct Game {
    pub id: i32,
    pub name: Vec<u8>,
    pub description: Vec<u8>,
    /// `YYYY-MM-DD`
    pub release_date: Vec<u8>,
    pub developer: Vec<u8>,
    pub publisher: Vec<u8>,
    pub genre: Vec<u8>,
    pub players: String,
    /// The address of a small picture
    pub cover: Vec<u8>,
}

/// Nothing when a part of the address is missing
fn address(folder: &[u8], file: &[u8]) -> Option<Vec<u8>> {
    let is_complete = !folder.is_empty() && !file.is_empty();
    is_complete.then(|| [folder, file].concat())
}

/// The numbers of the games of an answer
pub fn ids(json: &[u8]) -> Vec<i32> {
    let json = Json::parse(json).unwrap_or_default();
    let games = View::root(&json).get("data").get("games").items();
    games.filter_map(|game| game.get("id").integer()).collect()
}

pub fn check(json: &[u8]) -> Result<(), Problem> {
    let json = Json::parse(json).map_err(Problem::Unreadable)?;
    let root = View::root(&json);
    let covers = root.get("include").get("boxart");
    if !root.get("data").get("games").is_array() {
        Err(Problem::NoGames)
    } else if !covers.get("base_url").exists() || !covers.get("data").exists() {
        Err(Problem::NoCovers)
    } else {
        Ok(())
    }
}

/// Why the site refuses to answer: what it says, or a text that ES translates. None if it is not a refusal.
pub fn refusal(json: &[u8]) -> Option<Vec<u8>> {
    const WRONG_KEY: &[u8] = b"invalid api key";
    let json = Json::parse(json).ok()?;
    let text = until_zero(View::root(&json).get("status").text());
    let is_key = text
        .windows(WRONG_KEY.len())
        .any(|part| part.eq_ignore_ascii_case(WRONG_KEY));
    let text = if is_key { b"API KEY REFUSED" } else { text };
    (!text.is_empty()).then(|| text.to_vec())
}

/// The front of the box, else the first picture
fn cover(covers: View, id: i32) -> Option<Vec<u8>> {
    let pictures = covers.get("data").get(&id.to_string());
    let is_front =
        |picture: &View| picture.field("type") == b"boxart" && picture.field("side") == b"front";
    let picture = pictures
        .items()
        .find(is_front)
        .or(pictures.items().next())?;
    address(
        covers.get("base_url").field("thumb"),
        picture.field("filename"),
    )
}

/// The games that have a number and a name
pub fn games(json: &[u8], names: &Names) -> Vec<Game> {
    let json = Json::parse(json).unwrap_or_default();
    let root = View::root(&json);
    let covers = root.get("include").get("boxart");
    let game = |game: View| {
        let id = game.get("id").integer()?;
        let players: Option<i32> = game.get("players").integer();
        game.get("game_title").is_text().then(|| Game {
            id,
            name: game.field("game_title").to_vec(),
            description: game.field("overview").to_vec(),
            release_date: game.field("release_date").to_vec(),
            developer: names.join(Kind::Developers, game.get("developers")),
            publisher: names.join(Kind::Publishers, game.get("publishers")),
            genre: names.join(Kind::Genres, game.get("genres")),
            players: players
                .map(|players| players.to_string())
                .unwrap_or_default(),
            cover: cover(covers, id).unwrap_or_default(),
        })
    };
    root.get("data")
        .get("games")
        .items()
        .filter_map(game)
        .collect()
}

fn media_type(source: &[u8]) -> Cow<'_, [u8]> {
    let kind = match source {
        b"ss" | b"mixrbv2" | b"mixrbv1" | b"mixrbv" => b"screenshot".as_slice(),
        b"sstitle" => b"titlescreen",
        b"box-2D" | b"box-3D" => b"boxart",
        b"wheel" | b"marquee" | b"wheel-hd" => b"clearlogo",
        other => return Cow::Borrowed(other),
    };
    Cow::Borrowed(kind)
}

fn find_media<'a>(medias: &'a [(&'a [u8], &'a [u8])], source: &[u8]) -> &'a [u8] {
    let kind = media_type(source);
    medias
        .iter()
        .find(|(name, _)| *name == kind.as_ref())
        .map_or(b"", |(_, url)| *url)
}

/// The picture settings of the scraper.
pub struct MediaSettings<'a> {
    pub image_source: &'a [u8],
    pub thumb_source: &'a [u8],
    pub logo_source: &'a [u8],
    pub scrape_title_shot: bool,
    pub scrape_fanart: bool,
    pub scrape_box_back: bool,
}

/// The media of the result that the settings ask for.
pub fn result_media<'a>(
    medias: &'a [(&'a [u8], &'a [u8])],
    settings: &MediaSettings,
) -> Vec<(crate::metadata::Id, &'a [u8])> {
    use crate::metadata::Id;
    let mut result = Vec::new();
    let mut add = |id, source: &[u8]| {
        let url = find_media(medias, source);
        if !url.is_empty() {
            result.push((id, url));
        }
    };
    add(Id::Image, settings.image_source);
    if !settings.thumb_source.is_empty() && settings.thumb_source != settings.image_source {
        add(Id::Thumbnail, settings.thumb_source);
    }
    if !settings.logo_source.is_empty() {
        add(Id::Marquee, settings.logo_source);
    }
    if settings.scrape_title_shot {
        add(Id::TitleShot, b"sstitle");
    }
    if settings.scrape_fanart {
        add(Id::FanArt, b"fanart");
    }
    if settings.scrape_box_back {
        add(Id::BoxBack, b"box-2D-back");
    }
    result
}

/// The types and the addresses of the pictures of a game, best first
pub fn images(json: &[u8], id: i32) -> Vec<(Vec<u8>, Vec<u8>)> {
    let json = Json::parse(json).unwrap_or_default();
    let data = View::root(&json).get("data");
    let folders = data.get("base_url");
    let image = |image: View| {
        let kind = match image.field("type") {
            b"boxart" if image.field("side") == b"back" => b"box-2D-back",
            kind => kind,
        };
        let folder = if kind == b"fanart" { "large" } else { "medium" };
        let address = address(folders.field(folder), image.field("filename"))?;
        Some((kind.to_vec(), address))
    };
    let images = data.get("images").get(&id.to_string()).items();
    images.filter_map(image).collect()
}

/// The metadata of a result, in the order the old code set them. The date is left out when the site does not know it.
pub fn result_fields(
    game: &Game,
    genres: Option<&Genres>,
    host: &(impl DateHost + ?Sized),
) -> Vec<Field> {
    let mut fields = vec![
        (Id::Name, game.name.clone()),
        (Id::Desc, game.description.clone()),
    ];
    if !game.release_date.is_empty() {
        let (date, _valid) = host.date(&game.release_date, b"%Y-%m-%d");
        fields.push((Id::ReleaseDate, date));
    }
    fields.extend([
        (Id::Developer, game.developer.clone()),
        (Id::Publisher, game.publisher.clone()),
    ]);
    if !game.genre.is_empty() {
        fields.push((Id::Genre, game.genre.clone()));
        if let Some(genres) = genres {
            let ids = genres.find_all(without_spaces(&game.genre));
            if !ids.is_empty() {
                let value = ids
                    .iter()
                    .map(i32::to_string)
                    .collect::<Vec<_>>()
                    .join(",")
                    .into_bytes();
                fields.push((Id::GenreIds, value));
            }
        }
    }
    fields.push((Id::Players, game.players.as_bytes().to_vec()));
    fields.push((Id::Rating, b"-1".to_vec()));
    fields
}

/// The fields and medias of a result of TheGamesDB. None when it has no description and no media.
pub struct ResultData {
    pub fields: Vec<Field>,
    pub medias: Vec<(Id, Vec<u8>)>,
}

pub fn result(
    game: &Game,
    medias: &[(&[u8], &[u8])],
    settings: &MediaSettings,
    genres: Option<&Genres>,
    host: &(impl DateHost + ?Sized),
) -> Option<ResultData> {
    let fields = result_fields(game, genres, host);
    let medias = result_media(medias, settings)
        .into_iter()
        .map(|(id, url)| (id, url.to_vec()))
        .collect::<Vec<_>>();
    let keeps = !without_spaces(&game.description).is_empty() || !medias.is_empty();
    keeps.then_some(ResultData { fields, medias })
}

#[cfg(test)]
mod tests {
    use super::*;

    const PAGE: &[u8] = br#"{"data":{"games":[
        {"id":7,"game_title":"A","overview":"B","release_date":"1994-03-19","players":2,"developers":[1,9,2],"genres":null},
        {"id":8,"game_title":null},{"game_title":"C"},3]},
        "include":{"boxart":{"base_url":{"thumb":"https://t/"},"data":{"7":[
        {"type":"boxart","side":"back","filename":"b.jpg"},{"type":"boxart","side":"front","filename":"f.jpg"}]}}}}"#;

    #[test]
    fn games_of_a_page() {
        let mut names = Names::default();
        let developers = br#"{"data":{"developers":{"1":{"id":1,"name":"D"},"2":{"id":2,"name":"E"},"3":{"id":"3"}}}}"#;
        assert_eq!(names.read(Kind::Developers, developers), Ok(()));
        assert!(names.read(Kind::Genres, developers).is_err());
        assert!(!names.is_complete());
        assert_eq!(check(PAGE), Ok(()));
        assert_eq!(ids(PAGE), [7, 8]);
        let games = games(PAGE, &names);
        assert_eq!(games.len(), 1);
        assert_eq!(games[0].developer, b"D, E");
        assert_eq!(games[0].players, "2");
        assert_eq!(games[0].cover, b"https://t/f.jpg");
    }

    #[test]
    fn wrong_answers() {
        for wrong in [
            "[]",
            "\"x\"",
            "{}",
            r#"{"data":null}"#,
            r#"{"data":"quota"}"#,
            r#"{"data":{"games":{}}}"#,
        ] {
            assert_eq!(check(wrong.as_bytes()), Err(Problem::NoGames), "{wrong}");
        }
        assert_eq!(
            check(br#"{"data":{"games":[]},"include":[]}"#),
            Err(Problem::NoCovers)
        );
        assert!(matches!(check(b"<html>"), Err(Problem::Unreadable(_))));
    }

    #[test]
    fn refusals() {
        let key = br#"{"code":403,"status":"Invalid API key was provided.","remaining_monthly_allowance":0}"#;
        assert_eq!(refusal(key), Some(b"API KEY REFUSED".to_vec()));
        let other = refusal(br#"{"code":403,"status":"Monthly allowance exceeded"}"#);
        assert_eq!(other, Some(b"Monthly allowance exceeded".to_vec()));
        for text in ["", "Could not connect to server", "[]", r#"{"status":403}"#] {
            assert_eq!(refusal(text.as_bytes()), None, "{text}");
        }
    }

    #[test]
    fn media_follow_the_settings() {
        let medias: [(&[u8], &[u8]); 6] = [
            (b"screenshot", b"shot.png"),
            (b"titlescreen", b"title.png"),
            (b"boxart", b"box.png"),
            (b"clearlogo", b"logo.png"),
            (b"fanart", b"fan.png"),
            (b"box-2D-back", b"back.png"),
        ];
        let settings = MediaSettings {
            image_source: b"ss",
            thumb_source: b"box-2D",
            logo_source: b"wheel",
            scrape_title_shot: true,
            scrape_fanart: true,
            scrape_box_back: true,
        };
        let result = result_media(&medias, &settings);
        let ids: Vec<_> = result.iter().map(|(id, _)| *id).collect();
        assert_eq!(
            ids,
            [
                crate::metadata::Id::Image,
                crate::metadata::Id::Thumbnail,
                crate::metadata::Id::Marquee,
                crate::metadata::Id::TitleShot,
                crate::metadata::Id::FanArt,
                crate::metadata::Id::BoxBack
            ]
        );
        assert_eq!(result[0].1, b"shot.png");
        let same = MediaSettings {
            image_source: b"ss",
            thumb_source: b"ss",
            logo_source: b"",
            scrape_title_shot: false,
            scrape_fanart: false,
            scrape_box_back: false,
        };
        assert_eq!(result_media(&medias, &same).len(), 1);
    }

    #[test]
    fn pictures() {
        let json = br#"{"data":{"base_url":{"medium":"m/","large":"l/"},"images":{"7":[{"type":"fanart","filename":"a"},
            {"type":"boxart","side":"back","filename":"b"},{"type":"clearlogo","side":null,"filename":"c"},{"type":"x"}]}}}"#;
        let expected = [
            ("fanart", "l/a"),
            ("box-2D-back", "m/b"),
            ("clearlogo", "m/c"),
        ];
        assert_eq!(
            images(json, 7),
            expected.map(|(kind, address)| (kind.into(), address.into()))
        );
        assert!(images(json, 8).is_empty());
    }

    #[test]
    fn search_urls() {
        let numbers: [&[u8]; 2] = [b"4971", b" "];
        let by_name = search_request(b"key", b"", b"Game (USA)", &numbers);
        assert!(!by_name.is_by_id);
        assert_eq!(
            String::from_utf8_lossy(&by_name.url),
            "https://api.thegamesdb.net/v1/Games/ByGameName?apikey=key&fields=players,publishers,genres,overview,last_updated,rating,platform,coop,youtube,os,processor,ram,hdd,video,sound,alternates&include=boxart&name=Game%20%28USA%29&filter%5Bplatform%5D=4971,%20"
        );
        let by_id = search_request(b"key", b"id:42", b"ignored", &numbers);
        assert!(by_id.is_by_id);
        assert_eq!(
            String::from_utf8_lossy(&by_id.url),
            "https://api.thegamesdb.net/v1/Games/ByGameID?apikey=key&fields=players,publishers,genres,overview,last_updated,rating,platform,coop,youtube,os,processor,ram,hdd,video,sound,alternates&include=boxart&id=42"
        );
        let override_name = search_request(b"k", b"Other", b"ignored", &[]);
        assert!(String::from_utf8_lossy(&override_name.url).ends_with("&name=Other"));
        let no_platform = search_request(b"k", b"", b"A", &[]);
        assert!(!String::from_utf8_lossy(&no_platform.url).contains("filter"));
        let empty_platform = search_request(b"k", b"", b"A", &[b""]);
        assert!(String::from_utf8_lossy(&empty_platform.url).ends_with("&filter%5Bplatform%5D="));
        let short = search_request(b"k", b"id", b"A", &[]);
        assert!(!short.is_by_id);
    }

    #[test]
    fn resource_urls_paths_and_dependencies() {
        assert_eq!(resources_dir(b"/tmp/cache/"), b"/tmp/cache/scrapers");
        assert_eq!(resources_dir(b"/tmp//cache"), b"/tmp/cache/scrapers");
        assert_eq!(
            resource_url(b"/Genres", b"a b"),
            b"https://api.thegamesdb.net/v1/Genres?apikey=a%20b"
        );
        assert_eq!(
            images_url(b"key", 7),
            b"https://api.thegamesdb.net/v1/Games/Images?apikey=key&games_id=7"
        );
        let page = br#"{"data":{"games":[{"id":7},{"id":8}]}}"#;
        let deps = dependencies(page, b"k");
        assert_eq!(deps.len(), 2);
        assert_eq!(deps[0].0, b"7");
        assert_eq!(
            deps[1].1,
            b"https://api.thegamesdb.net/v1/Games/Images?apikey=k&games_id=8"
        );
        assert!(dependencies(b"nothing", b"k").is_empty());
    }

    struct FakeDate;
    impl DateHost for FakeDate {
        fn date(&self, text: &[u8], format: &[u8]) -> (Vec<u8>, bool) {
            (
                format!(
                    "{}|{}",
                    String::from_utf8_lossy(text),
                    String::from_utf8_lossy(format)
                )
                .into_bytes(),
                true,
            )
        }
    }

    #[test]
    fn result_fields_follow_the_old_order() {
        let game = Game {
            name: b"N".to_vec(),
            description: b"D".to_vec(),
            release_date: b"2020-01-02".to_vec(),
            developer: b"Dev".to_vec(),
            publisher: b"Pub".to_vec(),
            genre: b"Act".to_vec(),
            players: "2".into(),
            ..Game::default()
        };
        let fields = result_fields(&game, None, &FakeDate);
        let ids: Vec<_> = fields.iter().map(|(id, _)| *id).collect();
        assert_eq!(
            ids,
            [
                Id::Name,
                Id::Desc,
                Id::ReleaseDate,
                Id::Developer,
                Id::Publisher,
                Id::Genre,
                Id::Players,
                Id::Rating
            ]
        );
        assert_eq!(fields[2].1, b"2020-01-02|%Y-%m-%d");
        assert_eq!(fields[7].1, b"-1");
        let empty = result_fields(&Game::default(), None, &FakeDate);
        let ids: Vec<_> = empty.iter().map(|(id, _)| *id).collect();
        assert_eq!(
            ids,
            [
                Id::Name,
                Id::Desc,
                Id::Developer,
                Id::Publisher,
                Id::Players,
                Id::Rating
            ]
        );
        let no_date = Game {
            release_date: Vec::new(),
            ..Game {
                name: b"N".to_vec(),
                description: b"D".to_vec(),
                release_date: Vec::new(),
                developer: b"Dev".to_vec(),
                publisher: b"Pub".to_vec(),
                genre: b"Action".to_vec(),
                players: "2".into(),
                ..Game::default()
            }
        };
        let file = std::env::temp_dir().join(format!("es-gamesdb-genre-{}", std::process::id()));
        std::fs::write(
            &file,
            "<genres><genre><id>1</id><nom_en>Action</nom_en></genre><genre><id>3</id><nom_en>Shooter</nom_en><parent>1</parent></genre></genres>",
        )
        .unwrap();
        let genres = Genres::read(&file).unwrap();
        std::fs::remove_file(&file).unwrap();
        let fields = result_fields(&no_date, Some(&genres), &FakeDate);
        let place = fields.iter().position(|field| field.0 == Id::GenreIds);
        let place = place.unwrap();
        assert_eq!(fields[place].1, b"1");
        assert_eq!(fields[place - 1].0, Id::Genre);

        // The result is kept only with a description or a media.
        let settings = MediaSettings {
            image_source: b"ss",
            thumb_source: b"",
            logo_source: b"",
            scrape_title_shot: false,
            scrape_fanart: false,
            scrape_box_back: false,
        };
        assert!(result(&no_date, &[], &settings, None, &FakeDate).is_some());
        let mut blank = Game {
            description: b"  ".to_vec(),
            genre: Vec::new(),
            ..Game {
                name: b"N".to_vec(),
                description: b"  ".to_vec(),
                release_date: Vec::new(),
                developer: Vec::new(),
                publisher: Vec::new(),
                genre: Vec::new(),
                players: "1".into(),
                ..Game::default()
            }
        };
        assert!(result(&blank, &[], &settings, None, &FakeDate).is_none());
        blank.description = b" ".to_vec();
        assert!(result(&blank, &[], &settings, None, &FakeDate).is_none());
        let medias = [(b"screenshot".as_slice(), b"https://x/s.png".as_slice())];
        let found = result(&blank, &medias, &settings, None, &FakeDate).unwrap();
        assert_eq!(found.medias.len(), 1);
        assert_eq!(found.medias[0].0, Id::Image);
        assert_eq!(found.medias[0].1, b"https://x/s.png");
    }

    #[test]
    fn resource_files_and_wait() {
        assert_eq!(RESOURCES.len(), 3);
        assert_eq!(
            (RESOURCES[0].kind, RESOURCES[0].file, RESOURCES[0].endpoint),
            (Kind::Developers, "gamesdb_developers.json", "/Developers")
        );
        assert_eq!(
            (RESOURCES[1].kind, RESOURCES[1].file, RESOURCES[1].endpoint),
            (Kind::Publishers, "gamesdb_publishers.json", "/Publishers")
        );
        assert_eq!(
            (RESOURCES[2].kind, RESOURCES[2].file, RESOURCES[2].endpoint),
            (Kind::Genres, "gamesdb_genres.json", "/Genres")
        );
        assert_eq!(resource_wait_iterations(), 180);
        assert_eq!(RESOURCE_MAX_WAIT_MS, 90_000);
        assert_eq!(RESOURCE_POLL_MS, 500);
    }
}
