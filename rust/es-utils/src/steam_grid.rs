//! The answers of `SteamGridDB`, that are `{ "success": true, "data": ... }`.

use crate::json::Json;
use crate::json_view::View;
use crate::metadata::Id;
use crate::steam::{self, choose, is_same_title};
use crate::text::trim;

/// The address of the API of SteamGridDB.
pub const API_URL: &str = "https://www.steamgriddb.com/api/v2/";
/// A manual search keeps this many games: each one costs up to three requests.
pub const MAX_MANUAL_RESULTS: usize = 5;

fn url_encode(value: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    crate::http::encode(value, |piece| out.extend_from_slice(piece));
    out
}

/// The request for a game whose app id of Steam is known.
pub fn game_url(app_id: u32) -> String {
    format!("{API_URL}games/steam/{app_id}")
}

/// The request for the games that have this title.
pub fn search_url(title: &[u8]) -> Vec<u8> {
    let mut url = format!("{API_URL}search/autocomplete/").into_bytes();
    url.extend(url_encode(title));
    url
}

/// The request for the pictures of a game.
pub fn images_url(kind: Kind, reference: &str) -> Vec<u8> {
    let mut url = API_URL.as_bytes().to_vec();
    url.extend(images_path(kind, reference).as_bytes());
    url
}

/// A game on the site, from its Steam app.
pub fn app_reference(app_id: u32) -> String {
    format!("steam/{app_id}")
}

/// A game on the site, from its number.
pub fn game_reference(id: i32) -> String {
    format!("game/{id}")
}

/// The name kept when the result only gives pictures: the one of the game, unless it is still its file name.
pub fn kept_name<'a>(current_name: &'a [u8], file_stem: &[u8]) -> &'a [u8] {
    if !current_name.is_empty() && current_name != file_stem {
        current_name
    } else {
        b""
    }
}

/// The settings that say which pictures are wanted.
pub struct WantedSettings<'a> {
    pub image_source: &'a [u8],
    pub thumb_source: &'a [u8],
    pub logo_source: &'a [u8],
    pub scrape_fanart: bool,
}

/// Whether the scraper settings use this kind of picture.
pub fn is_wanted(kind: Kind, settings: &WantedSettings) -> bool {
    match kind {
        Kind::Cover => settings.image_source == b"box-2D" || settings.thumb_source == b"box-2D",
        Kind::Logo => !settings.logo_source.is_empty(),
        Kind::FanArt => settings.image_source == b"fanart" || settings.scrape_fanart,
    }
}

/// True when the user has entered an API key that can go in a header.
pub fn is_available(key: &[u8]) -> bool {
    !clean_key(key).is_empty()
}

/// The header that carries the key.
pub fn authorization(key: &[u8]) -> Vec<u8> {
    let mut header = b"Authorization: Bearer ".to_vec();
    header.extend(clean_key(key));
    header
}

/// How a request to SteamGridDB is made.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct RequestOptions {
    pub verify_ssl: bool,
    pub accept_compressed: bool,
    pub quiet_errors: bool,
}

/// For the pictures: the key is in the header, and a game without pictures is a 404.
pub const REQUEST_OPTIONS: RequestOptions = RequestOptions {
    verify_ssl: true,
    accept_compressed: true,
    quiet_errors: true,
};

/// To check whether a store picture exists.
pub const PROBE_OPTIONS: RequestOptions = RequestOptions {
    verify_ssl: true,
    accept_compressed: false,
    quiet_errors: true,
};

pub fn request_options(is_probe: bool) -> RequestOptions {
    if is_probe {
        PROBE_OPTIONS
    } else {
        REQUEST_OPTIONS
    }
}

/// What to do with the answer to the check of a store picture.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ProbeStep {
    Wait,
    Accepted,
    Ask,
}

pub fn probe_step(status: i32) -> ProbeStep {
    match status {
        0 => ProbeStep::Wait,
        200 => ProbeStep::Accepted,
        _ => ProbeStep::Ask,
    }
}

/// What to do with the answer to the request for the pictures.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ImageStep {
    Wait,
    Found,
    Missing,
    Failed,
}

pub fn image_step(status: i32) -> ImageStep {
    match status {
        0 => ImageStep::Wait,
        200 => ImageStep::Found,
        404 => ImageStep::Missing,
        _ => ImageStep::Failed,
    }
}

/// Whether SteamGridDB is asked for a picture of this kind. Box and fan art are only asked when the
/// store has none, unless the player prefers those of SteamGridDB; the logo of the store is tried
/// first when it exists.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Lookup {
    None,
    Ask,
    Probe,
}

pub fn lookup(kind: Kind, wanted: bool, preferred: bool, store_url: &[u8]) -> Lookup {
    if !wanted {
        return Lookup::None;
    }
    match kind {
        Kind::Logo => {
            if preferred || store_url.is_empty() {
                Lookup::Ask
            } else {
                Lookup::Probe
            }
        }
        Kind::Cover | Kind::FanArt => {
            if preferred || store_url.is_empty() {
                Lookup::Ask
            } else {
                Lookup::None
            }
        }
    }
}

/// How many games of a search are kept: all of them when a person chooses.
pub fn search_count(is_manual: bool) -> usize {
    if is_manual {
        MAX_MANUAL_RESULTS
    } else {
        1
    }
}

/// The games of a search answer, without the count of the caller.
pub fn search_auto(json: &[u8], title: &[u8], is_manual: bool) -> Vec<(i32, Vec<u8>)> {
    search(json, title, is_manual, search_count(is_manual))
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    Cover,
    Logo,
    FanArt,
}

/// The key of the player, without the blanks around it. Empty when it cannot be one: it goes in the header of a request.
pub fn clean_key(key: &[u8]) -> &[u8] {
    let key = trim(key);
    let is_right = key.iter().all(u8::is_ascii_graphic);
    if is_right {
        key
    } else {
        b""
    }
}

/// The request for the pictures of a game
pub fn images_path(kind: Kind, game: &str) -> String {
    let (folder, more) = match kind {
        Kind::Cover => ("grids", ",image/jpeg&dimensions=600x900,660x930,342x482"),
        Kind::Logo => ("logos", ""),
        Kind::FanArt => ("heroes", ",image/jpeg"),
    };
    format!("{folder}/{game}?types=static&nsfw=false&humor=false&mimes=image/png{more}")
}

/// Whether a picture is on the site itself, in a format that ES reads
fn is_usable(url: &[u8]) -> bool {
    let Some(address) = url.strip_prefix(b"https://") else {
        return false;
    };
    let host = address
        .split(|&byte| byte == b'/')
        .next()
        .unwrap_or_default();
    let path = url.split(|&byte| byte == b'?').next().unwrap_or_default();
    let is_on_site = host
        .strip_suffix(b".steamgriddb.com")
        .is_some_and(|name| !name.is_empty());
    let formats: [&[u8]; 3] = [b".png", b".jpg", b".jpeg"];
    is_on_site && formats.iter().any(|format| path.ends_with(format))
}

/// The address of the best picture. They come best first, but a fan art that is not larger than a full HD screen is
/// better.
pub fn image(json: &[u8], kind: Kind) -> Vec<u8> {
    let Ok(json) = Json::parse(json) else {
        return Vec::new();
    };
    let images = View::root(&json).get("data").items();
    let images: Vec<_> = images
        .filter(|image| is_usable(image.get("url").text()))
        .collect();
    let is_small = |image: &&View| image.get("width").integer().unwrap_or(0) <= 1920;
    let small = images
        .iter()
        .find(|image| kind != Kind::FanArt || is_small(image));
    let best = small.or(images.first());
    best.map(|image| image.get("url").text().to_vec())
        .unwrap_or_default()
}

/// The name of the only game of an answer
pub fn game_name(json: &[u8]) -> Vec<u8> {
    let json = Json::parse(json).unwrap_or_default();
    View::root(&json).get("data").get("name").text().to_vec()
}

/// The numbers and the names of the games of a search
pub fn search(json: &[u8], title: &[u8], keeps_others: bool, count: usize) -> Vec<(i32, Vec<u8>)> {
    let json = Json::parse(json).unwrap_or_default();
    let games = View::root(&json).get("data").items().filter_map(|item| {
        let name = item.get("name").text();
        let id = item.get("id").integer().filter(|&id| id > 0)?;
        (!name.is_empty()).then(|| (is_same_title(name, title), (id, name.to_vec())))
    });
    choose(games.collect(), keeps_others, count)
}

/// A game of SteamGridDB with its reference.
#[derive(Debug, PartialEq, Eq)]
pub struct Game {
    pub reference: Vec<u8>,
    pub name: Vec<u8>,
}

/// The games of an answer: by app id when the request named one, else the search results.
pub fn games(json: &[u8], app_reference: &[u8], title: &[u8], is_manual: bool) -> Vec<Game> {
    if app_reference.is_empty() {
        search(json, title, is_manual, search_count(is_manual))
            .into_iter()
            .map(|(id, name)| Game {
                reference: game_reference(id).into_bytes(),
                name,
            })
            .collect()
    } else {
        vec![Game {
            reference: app_reference.to_vec(),
            name: game_name(json),
        }]
    }
}

/// The fields and medias of a result of SteamGridDB. `name` replaces the name of the game when it is there.
pub struct ResultPlan {
    pub name: Option<Vec<u8>>,
    pub kept_name: Option<Vec<u8>>,
    pub medias: Vec<(Id, Vec<u8>, Vec<u8>)>,
}

/// What a result of SteamGridDB keeps of the game and of its pictures. None when it has no media.
pub fn result_plan(
    game_name: &[u8],
    current_name: &[u8],
    file_stem: &[u8],
    artwork: &steam::Artwork,
    settings: &steam::ArtworkSettings,
) -> Option<ResultPlan> {
    let medias = steam::artwork_urls(artwork, settings);
    if medias.is_empty() {
        return None;
    }
    let kept = kept_name(current_name, file_stem);
    Some(ResultPlan {
        name: (!game_name.is_empty()).then(|| game_name.to_vec()),
        kept_name: (!kept.is_empty()).then(|| kept.to_vec()),
        medias,
    })
}

/// The medias of the games that the settings ask for, in the order of the old loops.
pub fn wanted_lookups<'a>(
    references: &[&'a [u8]],
    settings: &WantedSettings,
) -> Vec<(usize, Kind, &'a [u8])> {
    let mut result = Vec::new();
    for (game, reference) in references.iter().enumerate() {
        for kind in [Kind::Cover, Kind::Logo, Kind::FanArt] {
            if is_wanted(kind, settings) {
                result.push((game, kind, *reference));
            }
        }
    }
    result
}

/// One picture of a game of the Steam store to try on SteamGridDB.
#[derive(Debug, PartialEq, Eq)]
pub struct StoreLookup {
    pub game: usize,
    pub kind: Kind,
    /// Ask or Probe
    pub action: Lookup,
    pub reference: Vec<u8>,
    pub current_url: Vec<u8>,
}

/// The pictures of the games of the Steam store to look for on SteamGridDB.
pub fn store_lookups(
    games: &[(u32, steam::Artwork)],
    settings: &WantedSettings,
    preferred: bool,
) -> Vec<StoreLookup> {
    let mut result = Vec::new();
    for (game, (app_id, artwork)) in games.iter().enumerate() {
        let reference = app_reference(*app_id).into_bytes();
        let mut add = |kind: Kind, current_url: &[u8]| {
            let wanted = is_wanted(kind, settings);
            let action = lookup(kind, wanted, preferred, current_url);
            if action != Lookup::None {
                result.push(StoreLookup {
                    game,
                    kind,
                    action,
                    reference: reference.clone(),
                    current_url: current_url.to_vec(),
                });
            }
        };
        add(Kind::Cover, artwork.box_art);
        add(Kind::FanArt, artwork.fanart);
        add(Kind::Logo, artwork.logo);
    }
    result
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pictures_of_the_site() {
        assert!(is_usable(b"https://cdn2.steamgriddb.com/grid/a.png?x"));
        for wrong in [
            "http://cdn2.steamgriddb.com/a.png",
            "https://.steamgriddb.com/a.png",
            "https://steamgriddb.com.example.com/a.png",
            "https://cdn2.steamgriddb.com/a.webp",
        ] {
            assert!(!is_usable(wrong.as_bytes()), "{wrong}");
        }
        assert_eq!(clean_key(b" 0a\n"), b"0a");
        assert_eq!(clean_key(b"a\r\nX: 1"), b"");
    }

    #[test]
    fn searching() {
        let json = br#"{"data":[{"id":1,"name":"Portal Knights"},{"id":0,"name":"Portal"},{"id":3,"name":"Portal II"}]}"#;
        assert_eq!(
            search(json, b"portal 2", false, 5),
            [(3, b"Portal II".to_vec())]
        );
        assert_eq!(search(json, b"portal 2", true, 5).len(), 2);
        assert_eq!(game_name(b"nothing"), b"");
    }

    #[test]
    fn urls_and_references() {
        assert_eq!(
            game_url(42),
            "https://www.steamgriddb.com/api/v2/games/steam/42"
        );
        assert_eq!(
            search_url(b"a b/c"),
            b"https://www.steamgriddb.com/api/v2/search/autocomplete/a%20b%2Fc"
        );
        assert_eq!(
            images_url(Kind::Cover, "steam/42"),
            b"https://www.steamgriddb.com/api/v2/grids/steam/42?types=static&nsfw=false&humor=false&mimes=image/png,image/jpeg&dimensions=600x900,660x930,342x482"
        );
        assert_eq!(app_reference(7), "steam/7");
        assert_eq!(game_reference(8), "game/8");
        assert_eq!(kept_name(b"Name", b"file"), b"Name");
        assert_eq!(kept_name(b"file", b"file"), b"");
        assert_eq!(kept_name(b"", b"file"), b"");
    }

    #[test]
    fn settings_choose_the_pictures() {
        let settings =
            |image: &'static [u8], thumb: &'static [u8], logo: &'static [u8], fanart: bool| {
                WantedSettings {
                    image_source: image,
                    thumb_source: thumb,
                    logo_source: logo,
                    scrape_fanart: fanart,
                }
            };
        let s = settings(b"ss", b"box-2D", b"wheel", false);
        assert!(is_wanted(Kind::Cover, &s));
        assert!(is_wanted(Kind::Logo, &s));
        assert!(!is_wanted(Kind::FanArt, &s));
        assert!(is_wanted(
            Kind::FanArt,
            &settings(b"fanart", b"", b"", false)
        ));
        assert!(is_wanted(
            Kind::Cover,
            &settings(b"box-2D", b"", b"", false)
        ));
        assert!(!is_wanted(Kind::Cover, &settings(b"ss", b"ss", b"", false)));
        assert!(!is_wanted(Kind::Logo, &settings(b"ss", b"", b"", true)));
        assert!(is_wanted(Kind::FanArt, &settings(b"ss", b"", b"", true)));
        assert!(is_available(b" key "));
        assert!(!is_available(b" \n "));
        assert_eq!(authorization(b" key\n"), b"Authorization: Bearer key");
        assert_eq!(request_options(false), REQUEST_OPTIONS);
        assert_eq!(request_options(true), PROBE_OPTIONS);
        assert!(!request_options(true).accept_compressed);
        let request = request_options(false);
        assert!(request.verify_ssl && request.quiet_errors);
    }

    #[test]
    fn answers_of_the_requests() {
        assert_eq!(probe_step(0), ProbeStep::Wait);
        assert_eq!(probe_step(200), ProbeStep::Accepted);
        assert_eq!(probe_step(404), ProbeStep::Ask);
        assert_eq!(probe_step(500), ProbeStep::Ask);
        assert_eq!(image_step(0), ImageStep::Wait);
        assert_eq!(image_step(200), ImageStep::Found);
        assert_eq!(image_step(404), ImageStep::Missing);
        assert_eq!(image_step(500), ImageStep::Failed);
        assert_eq!(image_step(3), ImageStep::Failed);
        assert_eq!(lookup(Kind::Cover, false, true, b""), Lookup::None);
        assert_eq!(lookup(Kind::Cover, true, true, b"u"), Lookup::Ask);
        assert_eq!(lookup(Kind::Cover, true, false, b""), Lookup::Ask);
        assert_eq!(lookup(Kind::Cover, true, false, b"u"), Lookup::None);
        assert_eq!(lookup(Kind::FanArt, true, true, b"u"), Lookup::Ask);
        assert_eq!(lookup(Kind::FanArt, true, false, b"u"), Lookup::None);
        assert_eq!(lookup(Kind::Logo, true, true, b"u"), Lookup::Ask);
        assert_eq!(lookup(Kind::Logo, true, false, b""), Lookup::Ask);
        assert_eq!(lookup(Kind::Logo, true, false, b"u"), Lookup::Probe);
        assert_eq!(lookup(Kind::Logo, false, false, b"u"), Lookup::None);
        assert_eq!(search_count(false), 1);
        assert_eq!(search_count(true), MAX_MANUAL_RESULTS);
    }

    #[test]
    fn result_plan_follows_the_old_rules() {
        let art = steam::Artwork {
            screenshot: b"s.png",
            box_art: b"https://x/box.png",
            logo: b"https://x/logo.jpg",
            fanart: b"",
        };
        let settings = steam::ArtworkSettings {
            image_source: b"box-2D",
            box_source: b"box-2D",
            logo_source: b"wheel",
            scrape_fanart: false,
        };
        let plan = result_plan(b"New Name", b"Old Name", b"Old Name", &art, &settings).unwrap();
        assert_eq!(plan.name, Some(b"New Name".to_vec()));
        assert_eq!(plan.kept_name, None);
        let ids: Vec<_> = plan.medias.iter().map(|(id, _, _)| *id).collect();
        assert_eq!(ids, [Id::Image, Id::Marquee]);
        assert_eq!(plan.medias[0].2, b".png");
        assert_eq!(plan.medias[1].2, b".jpg");

        let plan = result_plan(b"", b"Old Name", b"Old Name", &art, &settings).unwrap();
        assert_eq!(plan.name, None);
        assert_eq!(plan.kept_name, None);
        let plan = result_plan(b"", b"Old Name", b"oldname", &art, &settings).unwrap();
        assert_eq!(plan.kept_name, Some(b"Old Name".to_vec()));

        let no_art = steam::Artwork {
            screenshot: b"",
            box_art: b"",
            logo: b"",
            fanart: b"",
        };
        assert!(result_plan(b"", b"Old", b"Old", &no_art, &settings).is_none());
    }

    #[test]
    fn wanted_lookups_follow_the_settings() {
        let settings = WantedSettings {
            image_source: b"box-2D",
            thumb_source: b"",
            logo_source: b"wheel",
            scrape_fanart: true,
        };
        let refs: [&[u8]; 2] = [b"game/1", b"steam/2"];
        let lookups = wanted_lookups(&refs, &settings);
        assert_eq!(
            lookups
                .iter()
                .map(|(game, kind, reference)| (*game, *kind, *reference))
                .collect::<Vec<_>>(),
            [
                (0, Kind::Cover, b"game/1".as_slice()),
                (0, Kind::Logo, b"game/1".as_slice()),
                (0, Kind::FanArt, b"game/1".as_slice()),
                (1, Kind::Cover, b"steam/2".as_slice()),
                (1, Kind::Logo, b"steam/2".as_slice()),
                (1, Kind::FanArt, b"steam/2".as_slice()),
            ]
        );
        let no_logo = WantedSettings {
            logo_source: b"",
            ..settings
        };
        let lookups = wanted_lookups(&refs[..1], &no_logo);
        assert_eq!(lookups.len(), 2);
    }

    #[test]
    fn store_lookups_follow_the_store_pictures() {
        let games = [
            (
                10,
                steam::Artwork {
                    screenshot: b"",
                    box_art: b"https://store/box.png",
                    logo: b"https://store/logo.png",
                    fanart: b"https://store/fan.jpg",
                },
            ),
            (
                20,
                steam::Artwork {
                    screenshot: b"",
                    box_art: b"",
                    logo: b"",
                    fanart: b"",
                },
            ),
        ];
        let settings = WantedSettings {
            image_source: b"box-2D",
            thumb_source: b"",
            logo_source: b"wheel",
            scrape_fanart: true,
        };
        let lookups = store_lookups(&games, &settings, false);
        // Box and fan art are only asked when the store has none; the logo is probed when present.
        assert_eq!(
            lookups,
            [
                StoreLookup {
                    game: 0,
                    kind: Kind::Logo,
                    action: Lookup::Probe,
                    reference: b"steam/10".to_vec(),
                    current_url: b"https://store/logo.png".to_vec(),
                },
                StoreLookup {
                    game: 1,
                    kind: Kind::Cover,
                    action: Lookup::Ask,
                    reference: b"steam/20".to_vec(),
                    current_url: b"".to_vec(),
                },
                StoreLookup {
                    game: 1,
                    kind: Kind::FanArt,
                    action: Lookup::Ask,
                    reference: b"steam/20".to_vec(),
                    current_url: b"".to_vec(),
                },
                StoreLookup {
                    game: 1,
                    kind: Kind::Logo,
                    action: Lookup::Ask,
                    reference: b"steam/20".to_vec(),
                    current_url: b"".to_vec(),
                },
            ]
        );

        let preferred = store_lookups(&games[..1], &settings, true);
        assert_eq!(
            preferred
                .iter()
                .map(|lookup| (lookup.kind, lookup.action))
                .collect::<Vec<_>>(),
            [
                (Kind::Cover, Lookup::Ask),
                (Kind::FanArt, Lookup::Ask),
                (Kind::Logo, Lookup::Ask),
            ]
        );
    }

    #[test]
    fn games_of_an_answer() {
        let search = br#"{"data":[{"id":2,"name":"Portal"},{"id":3,"name":"Portal II"}]}"#;
        let found = games(search, b"", b"Portal", false);
        assert_eq!(found.len(), 1);
        assert_eq!(found[0].reference, b"game/2");
        assert_eq!(found[0].name, b"Portal");
        let found = games(search, b"", b"Portal", true);
        assert_eq!(found.len(), 2);
        let by_app = br#"{"data":{"id":7,"name":"Portal 2"}}"#;
        let found = games(by_app, b"steam/620", b"", false);
        assert_eq!(
            found,
            [Game {
                reference: b"steam/620".to_vec(),
                name: b"Portal 2".to_vec()
            }]
        );
        let empty_name = games(b"{}", b"steam/620", b"", false);
        assert_eq!(empty_name.len(), 1);
        assert_eq!(empty_name[0].name, b"");
    }
}
