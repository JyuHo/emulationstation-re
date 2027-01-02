//! The answers of `HfsDB`.

use crate::json::Json;
use crate::json_view::View;
use crate::metadata::without_spaces;
use crate::platform_services;
use crate::scraper_result::{DateHost, Field};
use crate::text::{remove_parenthesis, replace, split, trim};

/// The address of the API of HfsDB.
pub const API_BASE: &str = "https://db.hfsplay.fr/api/v1/";

fn url_encode(value: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    crate::http::encode(value, |piece| out.extend_from_slice(piece));
    out
}

/// The user and the password of the HFS login, separated by the first colon.
pub fn split_login(login: &[u8]) -> Option<(&[u8], &[u8])> {
    if login.is_empty() {
        return None;
    }
    let at = login.iter().position(|byte| *byte == b':')?;
    Some((&login[..at], &login[at + 1..]))
}

/// The request for a token: the body and the authorization header.
pub struct TokenRequest {
    pub url: &'static str,
    pub body: Vec<u8>,
    pub authorization: Vec<u8>,
}

pub fn token_request(login: &[u8]) -> Option<TokenRequest> {
    let (user, password) = split_login(login)?;
    let mut body = b"&username=".to_vec();
    body.extend(url_encode(user));
    body.extend(b"&password=");
    body.extend(url_encode(password));
    let authorization = [
        b"Authorization: Basic ".as_slice(),
        crate::http::base64(login).as_bytes(),
    ]
    .concat();
    Some(TokenRequest {
        url: "https://db.hfsplay.fr/api/v1/auth/token",
        body,
        authorization,
    })
}

/// The header that carries the token of a request.
pub fn authorization(token: &[u8]) -> Vec<u8> {
    let mut header = b"Authorization: Token ".to_vec();
    header.extend(token);
    header
}

/// The name searched: the override, or else the file name without its notes.
pub fn clean_name(name_override: &[u8], stem: &[u8]) -> Vec<u8> {
    if name_override.is_empty() {
        remove_parenthesis(stem)
    } else {
        name_override.to_vec()
    }
}

/// The search requests of a game. An arcade game is searched by its description; the others one
/// request per platform, or one without a platform when it has none.
pub fn search_urls(
    name_override: &[u8],
    stem: &[u8],
    platform_numbers: &[&[u8]],
    is_arcade: bool,
) -> Vec<Vec<u8>> {
    let clean = clean_name(name_override, stem);
    let mut urls = Vec::new();
    let mut use_md5 = false;
    if name_override.is_empty() && is_arcade {
        let mut url = API_BASE.as_bytes().to_vec();
        url.extend(b"games?medias__description=");
        url.extend(url_encode(&clean));
        url.extend(b"&system_id=29794");
        urls.push(url);
        use_md5 = true;
    }

    if !use_md5 {
        if !is_arcade {
            for numbers in platform_numbers {
                split(numbers, b',', true, |id| {
                    let id = trim(id);
                    let mut url = API_BASE.as_bytes().to_vec();
                    url.extend(b"games?search=");
                    url.extend(url_encode(&clean));
                    url.extend(b"&system=");
                    url.extend(url_encode(id));
                    url.extend(b"&limit=25");
                    urls.push(url);
                });
            }
        }
        if urls.is_empty() {
            let mut url = API_BASE.as_bytes().to_vec();
            url.extend(b"games?search=");
            url.extend(url_encode(&clean));
            url.extend(b"&limit=25");
            urls.push(url);
        }
    }
    urls
}

/// The language of the texts of a game, from the locale of ES: the part before the country, or English.
pub fn language(locale: &[u8]) -> Vec<u8> {
    if locale.is_empty() {
        return b"en".to_vec();
    }
    match locale.iter().position(|byte| *byte == b'_') {
        Some(at) => crate::case::lower(&locale[..at]),
        None => locale.to_vec(),
    }
}

/// A search by description stops at its first game.
pub fn stops_after_first(url: &[u8]) -> bool {
    crate::text::find(url, b"medias__description=", 0).is_some()
}

/// What is wrong with an answer that should have games
#[derive(Debug, PartialEq)]
pub enum Problem {
    Unreadable(&'static str),
    NoGames,
    WrongGames,
}

/// The kinds of medias that a player can choose, and where to look for each of them: a type, and a detail when it
/// matters. The first ones are better.
const MEDIAS: [&[(&str, &str)]; 10] = [
    // a picture of the game
    &[
        ("screenshot", "in game"),
        ("screenshot", "title"),
        ("screenshot", ""),
    ],
    // its title
    &[
        ("screenshot", "title"),
        ("screenshot", "in game"),
        ("screenshot", ""),
    ],
    // its box, flat then with a side
    &[
        ("cover2d", "front"),
        ("cover2d", ""),
        ("artwork", "Flyer"),
        ("cover3d", ""),
    ],
    &[("cover3d", ""), ("cover2d", "front")],
    // its logo, then the one of the arcade machine
    &[("logo", "")],
    &[("wheel", ""), ("artwork", "Marquee")],
    &[("video", "")],
    &[("manual", "")],
    // the background
    &[("wallpaper", ""), ("artwork", "")],
    // the back of the box
    &[("cover2d", "back")],
];

#[derive(Debug, Default, PartialEq)]
pub struct Game {
    pub system: Option<i32>,
    pub name: Vec<u8>,
    pub description: Vec<u8>,
    pub developer: Vec<u8>,
    pub publisher: Vec<u8>,
    pub genre: Vec<u8>,
    pub players: Vec<u8>,
    /// In the world, the United States, Europe and Japan: `YYYY-MM-DDTHH:MM:SS`
    pub release_dates: [Vec<u8>; 4],
    /// The addresses, in the order of `MEDIAS`
    pub medias: [Vec<u8>; MEDIAS.len()],
}

/// The key for the next requests
pub fn token(json: &[u8]) -> Vec<u8> {
    let json = Json::parse(json).unwrap_or_default();
    View::root(&json).field("token").to_vec()
}

pub fn check(json: &[u8]) -> Result<(), Problem> {
    let json = Json::parse(json).map_err(Problem::Unreadable)?;
    let root = View::root(&json);
    let count: i32 = root.get("count").integer().unwrap_or(0);
    if count <= 0 {
        Err(Problem::NoGames)
    } else if !root.get("results").is_array() {
        Err(Problem::WrongGames)
    } else {
        Ok(())
    }
}

/// The text in the language of the player, else in English
fn translated(game: View, field: &str, language: &str) -> Vec<u8> {
    let mut texts = [language, "en"]
        .into_iter()
        .map(|language| format!("{field}_{language}"));
    let name = texts.find(|name| game.get(name).is_text());
    name.map(|name| game.field(&name).to_vec())
        .unwrap_or_default()
}

/// "2 joueurs" gives "2"
fn player_count(text: &[u8]) -> Vec<u8> {
    let mut text = text.to_vec();
    for word in [" joueurs", " joueur", "+ de "] {
        let mut out = Vec::with_capacity(text.len());
        replace(&text, word.as_bytes(), b"", |piece| out.extend(piece));
        text = out;
    }
    text
}

fn read_details(source: View, game: &mut Game) {
    for detail in source.get("metadata").items() {
        let value = detail.field("value");
        if value.is_empty() {
            continue;
        }
        match detail.field("name") {
            b"genre" => game.genre = value.to_vec(),
            b"players" => game.players = player_count(value),
            b"developer" => game.developer = value.to_vec(),
            b"editor" | b"manufacturer" => game.publisher = value.to_vec(),
            _ => (),
        }
    }
}

/// Whether a media has this type and, unless it is empty, this detail
fn is_media(media: View, kind: &str, detail: &str) -> bool {
    let detail = detail.as_bytes();
    let name = format!("{kind}type");
    let is_detail =
        |entry: View| entry.field("name") == name.as_bytes() && entry.field("value") == detail;
    media.get("file").is_text()
        && media.field("type") == kind.as_bytes()
        && (detail.is_empty()
            || media.field("description") == detail
            || media.get("metadata").items().any(is_detail))
}

fn read_game(source: View, language: &str) -> Game {
    let medias = source.get("medias");
    let media = |tags: &[(&str, &str)]| {
        let mut found = tags.iter().filter_map(|(kind, detail)| {
            let mut medias = medias.items();
            medias.find(|media| is_media(*media, kind, detail))
        });
        found
            .next()
            .map(|media| media.field("file").to_vec())
            .unwrap_or_default()
    };
    let date = |place| source.field(&format!("released_at_{place}")).to_vec();
    let mut game = Game {
        system: source.get("system").get("id").integer(),
        name: translated(source, "name", language),
        description: translated(source, "description", language),
        release_dates: ["WORLD", "US", "PAL", "JPN"].map(date),
        medias: MEDIAS.map(media),
        ..Game::default()
    };
    read_details(source, &mut game);
    game
}

/// One game for each result, even if it has nothing. The language has two letters.
pub fn games(json: &[u8], language: &str) -> Vec<Game> {
    let json = Json::parse(json).unwrap_or_default();
    let results = View::root(&json).get("results").items();
    results.map(|game| read_game(game, language)).collect()
}

/// The games of an answer, keeping only the first one for a search by description.
pub fn games_stopping(json: &[u8], language: &str, stops_after_first: bool) -> Vec<Game> {
    let mut games = games(json, language);
    if stops_after_first {
        games.truncate(1);
    }
    games
}

pub fn media_index(source: &[u8]) -> Option<usize> {
    Some(match source {
        b"ss" | b"mixrbv" | b"mixrbv1" | b"mixrbv2" => 0,
        b"sstitle" => 1,
        b"box-2D" => 2,
        b"box-3D" => 3,
        b"wheel" | b"wheel-hd" => 4,
        b"marquee" => 5,
        b"video" => 6,
        b"manual" => 7,
        b"fanart" => 8,
        b"box-2D-back" => 9,
        _ => return None,
    })
}

fn find_media<'a>(medias: &[&'a [u8]], source: &[u8]) -> &'a [u8] {
    media_index(source)
        .and_then(|index| medias.get(index))
        .copied()
        .unwrap_or(b"")
}

/// The picture settings of the scraper.
pub struct MediaSettings<'a> {
    pub image_source: &'a [u8],
    pub thumb_source: &'a [u8],
    pub logo_source: &'a [u8],
    pub scrape_title_shot: bool,
    pub scrape_videos: bool,
    pub scrape_manual: bool,
    pub scrape_fanart: bool,
    pub scrape_box_back: bool,
}

/// The media of the result that the settings ask for.
pub fn result_media<'a>(
    medias: &[&'a [u8]],
    settings: &MediaSettings,
) -> Vec<(crate::metadata::Id, &'a [u8], &'a [u8])> {
    use crate::metadata::Id;
    let mut result = Vec::new();
    let mut add = |id, source: &[u8], with_extension: bool| {
        let url = find_media(medias, source);
        if !url.is_empty() {
            let format = if with_extension {
                crate::path::extension(url, true)
            } else {
                b""
            };
            result.push((id, url, format));
        }
    };
    add(Id::Image, settings.image_source, true);
    if !settings.thumb_source.is_empty() && settings.thumb_source != settings.image_source {
        add(Id::Thumbnail, settings.thumb_source, true);
    }
    if !settings.logo_source.is_empty() {
        add(Id::Marquee, settings.logo_source, true);
    }
    if settings.scrape_title_shot {
        add(Id::TitleShot, b"sstitle", true);
    }
    if settings.scrape_videos {
        add(Id::Video, b"video", false);
    }
    if settings.scrape_manual {
        add(Id::Manual, b"manual", false);
    }
    if settings.scrape_fanart {
        add(Id::FanArt, b"fanart", true);
    }
    if settings.scrape_box_back {
        add(Id::BoxBack, b"box-2D-back", false);
    }
    result
}

/// The metadata fields and medias of a result of HfsDB. None when an arcade game belongs to a home computer.
pub struct ResultData {
    pub fields: Vec<Field>,
    pub medias: Vec<(crate::metadata::Id, Vec<u8>, Vec<u8>)>,
}

pub fn result(
    game: &Game,
    arcade_game: bool,
    settings: &MediaSettings,
    host: &(impl DateHost + ?Sized),
) -> Option<ResultData> {
    use crate::metadata::Id;
    if arcade_game && platform_services::is_home_system(game.system.unwrap_or(-1)) {
        return None;
    }
    let mut fields: Vec<Field> = vec![
        (Id::Name, game.name.clone()),
        (Id::Desc, game.description.clone()),
        (Id::Developer, game.developer.clone()),
        (Id::Publisher, game.publisher.clone()),
        (Id::Genre, game.genre.clone()),
        (Id::Players, game.players.clone()),
    ];
    for release in &game.release_dates {
        if !release.is_empty() {
            let (date, valid) = host.date(release, b"%Y-%m-%dT%H:%M:%S");
            if valid {
                fields.push((Id::ReleaseDate, date));
                break;
            }
        }
    }
    fields.push((Id::Rating, b"-1".to_vec()));

    let medias_ref: [&[u8]; 10] = std::array::from_fn(|index| &game.medias[index][..]);
    let medias = result_media(&medias_ref, settings)
        .into_iter()
        .map(|(id, url, format)| (id, url.to_vec(), format.to_vec()))
        .collect::<Vec<_>>();
    let keeps = !without_spaces(&game.description).is_empty() || !medias.is_empty();
    keeps.then_some(ResultData { fields, medias })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_game() {
        let json = br#"{"count":1,"results":[{"system":{"id":7},"name_en":"A","name_fr":"B","description_en":"C",
            "released_at_US":"1994-03-19T00:00:00","metadata":[{"name":"players","value":"+ de 2 joueurs"},
            {"name":"editor","value":"Sega"},{"name":"genre","value":""},{"name":"genre"},null],
            "medias":[{"type":"screenshot","file":"s"},{"type":"screenshot","file":"t","description":"title"},
            {"type":"cover2d","file":"f","metadata":[{"name":"other","value":"back"},{"name":"cover2dtype","value":"front"}]},
            {"type":"cover2d","file":"b","metadata":[{"name":"cover2dtype","value":"back"}]},{"type":"video"}]}]}"#;
        assert_eq!(check(json), Ok(()));
        let games = games(json, "fr");
        let [game] = &games[..] else {
            panic!("one game")
        };
        assert_eq!(
            (&game.name[..], &game.description[..]),
            (&b"B"[..], &b"C"[..])
        );
        assert_eq!(
            (&game.players[..], &game.publisher[..]),
            (&b"2"[..], &b"Sega"[..])
        );
        assert_eq!(game.system, Some(7));
        assert_eq!(game.release_dates[1], b"1994-03-19T00:00:00");
        let medias = game
            .medias
            .each_ref()
            .map(|media| String::from_utf8_lossy(media).into_owned());
        assert_eq!(medias, ["t", "t", "f", "f", "", "", "", "", "", "b"]);
    }

    #[test]
    fn media_follow_the_settings() {
        let medias: [&[u8]; 10] = [
            b"s.png",
            b"t.png",
            b"b.png",
            b"b3.png",
            b"l.png",
            b"m.png",
            b"v.mp4",
            b"manual.pdf",
            b"fan.png",
            b"back.png",
        ];
        let settings = MediaSettings {
            image_source: b"ss",
            thumb_source: b"box-2D",
            logo_source: b"wheel",
            scrape_title_shot: true,
            scrape_videos: true,
            scrape_manual: true,
            scrape_fanart: true,
            scrape_box_back: true,
        };
        let result = result_media(&medias, &settings);
        let ids: Vec<_> = result.iter().map(|(id, _, _)| *id).collect();
        assert_eq!(
            ids,
            [
                crate::metadata::Id::Image,
                crate::metadata::Id::Thumbnail,
                crate::metadata::Id::Marquee,
                crate::metadata::Id::TitleShot,
                crate::metadata::Id::Video,
                crate::metadata::Id::Manual,
                crate::metadata::Id::FanArt,
                crate::metadata::Id::BoxBack
            ]
        );
        assert_eq!((result[0].1, result[0].2), (&b"s.png"[..], &b".png"[..]));
        assert_eq!(result[4].2, b"");
        let same = MediaSettings {
            image_source: b"ss",
            thumb_source: b"ss",
            logo_source: b"",
            scrape_title_shot: false,
            scrape_videos: false,
            scrape_manual: false,
            scrape_fanart: false,
            scrape_box_back: false,
        };
        assert_eq!(result_media(&medias, &same).len(), 1);
    }

    #[test]
    fn wrong_answers() {
        for wrong in ["[]", "\"x\"", "{}", r#"{"count":0}"#, r#"{"count":"1"}"#] {
            assert_eq!(check(wrong.as_bytes()), Err(Problem::NoGames), "{wrong}");
        }
        assert_eq!(
            check(br#"{"count":1,"results":{}}"#),
            Err(Problem::WrongGames)
        );
        assert!(matches!(check(b"<html>"), Err(Problem::Unreadable(_))));
        assert_eq!(games(br#"{"results":[null]}"#, "fr"), [Game::default()]);
        assert_eq!(token(br#"{"token":"abc"}"#), b"abc");
        assert_eq!(token(br#"{"token":null}"#), b"");
    }

    #[test]
    fn requests_and_names() {
        assert_eq!(
            split_login(b"user:pa:ss"),
            Some((&b"user"[..], &b"pa:ss"[..]))
        );
        assert_eq!(split_login(b"user"), None);
        assert_eq!(split_login(b""), None);
        let request = token_request(b"user:pa ss").unwrap();
        assert_eq!(request.url, "https://db.hfsplay.fr/api/v1/auth/token");
        assert_eq!(request.body, b"&username=user&password=pa%20ss");
        assert_eq!(
            request.authorization,
            b"Authorization: Basic dXNlcjpwYSBzcw=="
        );
        assert!(token_request(b"nocolon").is_none());
        assert_eq!(authorization(b"abc"), b"Authorization: Token abc");
        assert_eq!(clean_name(b"", b"Game (USA) [!]"), b"Game");
        assert_eq!(clean_name(b"My:Game", b"Game (USA)"), b"My:Game");

        let numbers: [&[u8]; 2] = [b"1, 2", b""];
        let urls = search_urls(b"", b"Game (USA)", &numbers, false);
        assert_eq!(urls.len(), 2);
        assert_eq!(
            urls[0],
            b"https://db.hfsplay.fr/api/v1/games?search=Game&system=1&limit=25"
        );
        assert_eq!(
            urls[1],
            b"https://db.hfsplay.fr/api/v1/games?search=Game&system=2&limit=25"
        );
        let empty = search_urls(b"Game", b"", &[b""], false);
        assert_eq!(empty.len(), 1);
        assert_eq!(
            empty[0],
            b"https://db.hfsplay.fr/api/v1/games?search=Game&limit=25"
        );
        let no_platform = search_urls(b"My Game", b"ignored", &[], false);
        assert_eq!(no_platform.len(), 1);
        assert_eq!(
            no_platform[0],
            b"https://db.hfsplay.fr/api/v1/games?search=My%20Game&limit=25"
        );
        let arcade = search_urls(b"", b"Game (World)", &numbers, true);
        assert_eq!(arcade.len(), 1);
        assert_eq!(
            arcade[0],
            b"https://db.hfsplay.fr/api/v1/games?medias__description=Game&system_id=29794"
        );
        let arcade_override = search_urls(b"Other (USA)", b"ignored", &numbers, true);
        assert_eq!(arcade_override.len(), 1);
        assert_eq!(
            arcade_override[0],
            b"https://db.hfsplay.fr/api/v1/games?search=Other%20%28USA%29&limit=25"
        );
    }

    #[test]
    fn languages_and_description_searches() {
        assert_eq!(language(b""), b"en");
        assert_eq!(language(b"fr_FR"), b"fr");
        assert_eq!(language(b"FR_ca"), b"fr");
        assert_eq!(language(b"de"), b"de");
        assert_eq!(language(b"_FR"), b"");
        assert!(stops_after_first(
            b"https://x/games?medias__description=Game&system_id=29794"
        ));
        assert!(!stops_after_first(b"https://x/games?search=Game&limit=25"));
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
                text != b"bad",
            )
        }
    }

    #[test]
    fn result_fields_follow_the_old_order() {
        let game = Game {
            name: b"N".to_vec(),
            description: b"D".to_vec(),
            developer: b"Dev".to_vec(),
            publisher: b"Pub".to_vec(),
            genre: b"Act".to_vec(),
            players: b"2".to_vec(),
            release_dates: [
                b"bad".to_vec(),
                b"1994-03-19T00:00:00".to_vec(),
                b"2000-01-01T00:00:00".to_vec(),
                Vec::new(),
            ],
            medias: [
                b"https://x/s.png".to_vec(),
                Vec::new(),
                Vec::new(),
                Vec::new(),
                Vec::new(),
                Vec::new(),
                Vec::new(),
                Vec::new(),
                Vec::new(),
                Vec::new(),
            ],
            ..Game::default()
        };
        let settings = MediaSettings {
            image_source: b"ss",
            thumb_source: b"",
            logo_source: b"",
            scrape_title_shot: false,
            scrape_videos: false,
            scrape_manual: false,
            scrape_fanart: false,
            scrape_box_back: false,
        };
        let found = result(&game, false, &settings, &FakeDate).unwrap();
        let ids: Vec<_> = found.fields.iter().map(|(id, _)| *id).collect();
        assert_eq!(
            ids,
            [
                crate::metadata::Id::Name,
                crate::metadata::Id::Desc,
                crate::metadata::Id::Developer,
                crate::metadata::Id::Publisher,
                crate::metadata::Id::Genre,
                crate::metadata::Id::Players,
                crate::metadata::Id::ReleaseDate,
                crate::metadata::Id::Rating,
            ]
        );
        assert_eq!(found.fields[6].1, b"1994-03-19T00:00:00|%Y-%m-%dT%H:%M:%S");
        assert_eq!(found.fields[7].1, b"-1");
        assert_eq!(found.medias.len(), 1);
        assert_eq!(found.medias[0].0, crate::metadata::Id::Image);
        assert_eq!(found.medias[0].1, b"https://x/s.png");
        assert_eq!(found.medias[0].2, b".png");

        // A whitespace-only description does not keep a result without medias.
        let mut whitespace = Game {
            description: b"  ".to_vec(),
            ..Game::default()
        };
        assert!(result(&whitespace, false, &settings, &FakeDate).is_none());
        whitespace.genre = b"x".to_vec();
        whitespace.name = b"n".to_vec();
        assert!(result(&whitespace, false, &settings, &FakeDate).is_none());
        whitespace.description = b" a ".to_vec();
        assert!(result(&whitespace, false, &settings, &FakeDate).is_some());

        let mut arcade = Game {
            system: Some(29794),
            description: b"D".to_vec(),
            ..Game::default()
        };
        assert!(result(&arcade, true, &settings, &FakeDate).is_some());
        arcade.system = Some(82826);
        assert!(result(&arcade, true, &settings, &FakeDate).is_none());
        arcade.system = None;
        assert!(result(&arcade, true, &settings, &FakeDate).is_some());

        // Invalid dates are skipped and another one is tried.
        let mut no_date = Game {
            description: b"D".to_vec(),
            release_dates: [b"bad".to_vec(), Vec::new(), Vec::new(), Vec::new()],
            ..Game::default()
        };
        no_date.name = b"N".to_vec();
        let found = result(&no_date, false, &settings, &FakeDate).unwrap();
        assert!(!found
            .fields
            .iter()
            .any(|(id, _)| *id == crate::metadata::Id::ReleaseDate));
    }

    #[test]
    fn media_sources() {
        let sources = [
            (b"ss".as_slice(), Some(0)),
            (b"mixrbv", Some(0)),
            (b"mixrbv1", Some(0)),
            (b"mixrbv2", Some(0)),
            (b"sstitle", Some(1)),
            (b"box-2D", Some(2)),
            (b"box-3D", Some(3)),
            (b"wheel", Some(4)),
            (b"wheel-hd", Some(4)),
            (b"marquee", Some(5)),
            (b"video", Some(6)),
            (b"manual", Some(7)),
            (b"fanart", Some(8)),
            (b"box-2D-back", Some(9)),
            (b"", None),
            (b"other", None),
        ];
        for (source, expected) in sources {
            assert_eq!(media_index(source), expected, "{source:?}");
        }
    }

    #[test]
    fn description_searches_keep_the_first_game() {
        let json = br#"{"results":[{"name_en":"A"},{"name_en":"B"}]}"#;
        assert_eq!(games(json, "en").len(), 2);
        let first = games_stopping(json, "en", true);
        assert_eq!(first.len(), 1);
        assert_eq!(first[0].name, b"A");
        assert_eq!(games_stopping(json, "en", false).len(), 2);
        assert!(games_stopping(br#"{"results":[]}"#, "en", true).is_empty());
    }
}
