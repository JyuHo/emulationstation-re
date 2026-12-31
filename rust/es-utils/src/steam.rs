//! The titles, the languages and the searches of the Steam store.

/// A manual search keeps this many games: each one costs a request to describe it.
pub const MAX_MANUAL_RESULTS: usize = 8;
/// A launcher file larger than this is not read.
pub const MAX_LAUNCHER_SIZE: u64 = 16384;

fn url_encode(value: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    crate::http::encode(value, |piece| out.extend_from_slice(piece));
    out
}

/// Whether the PC and Moonlight systems can be scraped by Steam.
pub fn supports_platform(has_pc: bool, has_moonlight: bool) -> bool {
    has_pc || has_moonlight
}

/// Whether a file with this extension can name a Steam app.
pub fn is_launcher(extension: &[u8]) -> bool {
    let extension = crate::case::lower(extension);
    matches!(&extension[..], b".steam" | b".url" | b".desktop" | b".sh")
}

/// The app id of a launcher file. Only a `.steam` file is named after its app: "2048.sh" is a game called 2048.
pub fn launcher_app_id(extension: &[u8], stem: &[u8], content: &[u8]) -> u32 {
    if !is_launcher(extension) {
        return 0;
    }
    let extension = crate::case::lower(extension);
    let stem = if extension == b".steam" { stem } else { b"" };
    app_id(stem, content)
}

/// What to ask the store: the app when the file names one, and the title.
#[derive(Debug, PartialEq, Eq)]
pub struct Query {
    pub app_id: u32,
    pub title: Vec<u8>,
}

/// The title to search and the app id of a game. `name_override` is the one the player typed.
pub fn query(name_override: &[u8], stem: &[u8], game_name: &[u8], app_id: u32) -> Query {
    let mut title = name_override.to_vec();
    let mut found_app = 0;
    if title.is_empty() {
        title = remove_parenthesis(stem);
        found_app = app_id;
        if found_app != 0 {
            title = game_name.to_vec();
            if title == stem {
                title.clear();
            }
        }
    }
    let mut replaced = Vec::with_capacity(title.len());
    replace(&title, b"_", b" ", |piece| {
        replaced.extend_from_slice(piece)
    });
    Query {
        app_id: found_app,
        title: trim(&replaced).to_vec(),
    }
}

/// The search request of the store, in English: the results are localized afterwards.
pub fn search_url(title: &[u8]) -> Vec<u8> {
    let mut url = b"https://store.steampowered.com/api/storesearch/?cc=US&l=english&term=".to_vec();
    url.extend(url_encode(title));
    url
}

/// The request that asks the store to describe these apps, in the language of ES.
pub fn items_url(ids: &[u32], locale: &[u8]) -> Vec<u8> {
    let language = language(locale);
    let request = items_request(ids, language);
    let mut url =
        b"https://api.steampowered.com/IStoreBrowseService/GetItems/v1/?input_json=".to_vec();
    url.extend(url_encode(request.as_bytes()));
    url
}

/// How many games of a search are kept: all of them when a person chooses.
pub fn search_count(is_manual: bool) -> usize {
    if is_manual {
        MAX_MANUAL_RESULTS
    } else {
        1
    }
}

/// The apps of a search answer, without the count of the caller.
pub fn search_auto(json: &[u8], title: &[u8], is_manual: bool) -> Vec<u32> {
    search(json, title, is_manual, search_count(is_manual))
}

/// How a request to the store is made.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct RequestOptions {
    pub verify_ssl: bool,
    pub accept_compressed: bool,
}

pub const REQUEST_OPTIONS: RequestOptions = RequestOptions {
    verify_ssl: true,
    accept_compressed: true,
};

use crate::genre::Genres;
use crate::json::Json;
use crate::json_view::View;
use crate::metadata::{without_spaces, Id};
use crate::text::{find, remove_parenthesis, replace, trim};

fn parse_id(text: &[u8]) -> u32 {
    let is_number = text.len() <= 10 && text.iter().all(u8::is_ascii_digit);
    let number = std::str::from_utf8(text).ok().filter(|_| is_number);
    number.and_then(|number| number.parse().ok()).unwrap_or(0)
}

/// The app that a file starts: `1245620.steam`, or a file with the number or `steam://rungameid/<number>`. 0 when there
/// is none: a game that is not from Steam has a number of 64 bits.
pub fn app_id(stem: &[u8], content: &[u8]) -> u32 {
    let id = parse_id(stem);
    if id != 0 {
        return id;
    }
    for start in ["steam://rungameid/", "steam://run/", "-applaunch "] {
        if let Some(position) = find(content, start.as_bytes(), 0) {
            let id = &content[position + start.len()..];
            let count = id.iter().take_while(|byte| byte.is_ascii_digit()).count();
            return parse_id(&id[..count]);
        }
    }
    parse_id(trim(content))
}

/// `fr_FR` gives `french`. English for a language that Steam does not have.
pub fn language(locale: &[u8]) -> &'static str {
    #[rustfmt::skip]
    const LANGUAGES: [(&str, &str); 27] = [
        ("ar", "arabic"), ("cs", "czech"), ("de", "german"), ("el", "greek"), ("es", "spanish"), ("es_MX", "latam"),
        ("fi", "finnish"), ("fr", "french"), ("hu", "hungarian"), ("id", "indonesian"), ("it", "italian"),
        ("ja", "japanese"), ("ko", "koreana"), ("nb", "norwegian"), ("nl", "dutch"), ("nn", "norwegian"),
        ("pl", "polish"), ("pt", "portuguese"), ("pt_BR", "brazilian"), ("ro", "romanian"), ("ru", "russian"),
        ("sv", "swedish"), ("tr", "turkish"), ("uk", "ukrainian"), ("vi", "vietnamese"), ("zh", "schinese"),
        ("zh_TW", "tchinese"),
    ];
    let find = |name: &[u8]| {
        LANGUAGES
            .iter()
            .find(|(locale, _)| locale.as_bytes() == name)
    };
    let short = locale
        .split(|&byte| byte == b'_')
        .next()
        .unwrap_or_default();
    find(&locale[..locale.len().min(5)])
        .or_else(|| find(short))
        .map_or("english", |(_, language)| language)
}

/// The words of a title, in lowercase, with the Roman numerals as numbers
fn title_words(title: &[u8]) -> Vec<Vec<u8>> {
    const NUMERALS: [&[u8]; 9] = [
        b"ii", b"iii", b"iv", b"v", b"vi", b"vii", b"viii", b"ix", b"x",
    ];
    // (TM), (R) and the apostrophes do not separate words; the dashes and the space that keeps words together do
    let marks = ["\u{2122}", "\u{AE}", "\u{2019}", "'"].map(|mark| (mark, ""));
    let separators = ["\u{2013}", "\u{2014}", "\u{A0}"].map(|mark| (mark, " "));
    let mut title = title.to_vec();
    for (what, with) in marks.iter().chain(&separators) {
        let mut out = Vec::with_capacity(title.len());
        replace(&title, what.as_bytes(), with.as_bytes(), |piece| {
            out.extend(piece)
        });
        title = out;
    }

    let mut words = Vec::new();
    let is_separator = |byte: &u8| byte.is_ascii() && !byte.is_ascii_alphanumeric();
    for piece in title.split_inclusive(is_separator) {
        let word = piece.strip_suffix(b"&").unwrap_or(piece);
        let end = word.iter().position(is_separator).unwrap_or(word.len());
        let word = word[..end].to_ascii_lowercase();
        if let Some(number) = NUMERALS.iter().position(|numeral| *numeral == word) {
            words.push((number + 2).to_string().into_bytes());
        } else if !word.is_empty() {
            words.push(word);
        }
        if piece.ends_with(b"&") {
            words.push(b"and".to_vec());
        }
    }
    words
}

/// Whether both titles are the same game. The case, the punctuation, the Roman numerals and the names of editions do
/// not count; any other word does.
pub fn is_same_title(left: &[u8], right: &[u8]) -> bool {
    #[rustfmt::skip]
    const EDITION: [&[u8]; 19] = [
        b"anniversary", b"complete", b"cut", b"definitive", b"deluxe", b"directors", b"edition", b"enhanced", b"final",
        b"game", b"gold", b"goty", b"hd", b"of", b"remastered", b"special", b"the", b"ultimate", b"year",
    ];
    let words = |title| {
        let mut words = title_words(title);
        while words.len() > 1
            && words
                .last()
                .is_some_and(|word| EDITION.contains(&&word[..]))
        {
            words.pop();
        }
        words
    };
    let (left, right) = (words(left), words(right));
    !left.is_empty() && left == right
}

/// The results with the right title, then the others when a person is going to choose
pub fn choose<T>(results: Vec<(bool, T)>, keeps_others: bool, count: usize) -> Vec<T> {
    let (same, others): (Vec<_>, Vec<_>) = results.into_iter().partition(|(is_same, _)| *is_same);
    let others = others.into_iter().filter(|_| keeps_others);
    let results = same.into_iter().chain(others).take(count);
    results.map(|(_, result)| result).collect()
}

/// The game of a Steam result.
pub struct ResultGame<'a> {
    pub name: &'a [u8],
    pub description: &'a [u8],
    pub developer: &'a [u8],
    pub publisher: &'a [u8],
    pub genre: &'a [u8],
    pub release_date: &'a [u8],
    pub players: &'a [u8],
    pub rating: f32,
}

/// The metadata of a Steam result: the rating is `-1` when it is not scraped or unknown.
pub fn result_fields(
    game: &ResultGame,
    scrape_ratings: bool,
    genres: Option<&Genres>,
) -> Vec<(Id, Vec<u8>)> {
    let rating = if scrape_ratings && game.rating >= 0.0 {
        format!("{:.6}", game.rating).into_bytes()
    } else {
        b"-1".to_vec()
    };
    let mut fields = vec![
        (Id::Name, game.name.to_vec()),
        (Id::Desc, game.description.to_vec()),
        (Id::Developer, game.developer.to_vec()),
        (Id::Publisher, game.publisher.to_vec()),
        (Id::Players, game.players.to_vec()),
        (Id::Rating, rating),
    ];
    if !game.release_date.is_empty() {
        fields.push((Id::ReleaseDate, game.release_date.to_vec()));
    }
    if !game.genre.is_empty() {
        fields.push((Id::Genre, game.genre.to_vec()));
        if let Some(genres) = genres {
            let ids = genres.find_all(without_spaces(game.genre));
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
    fields
}

/// The video of a Steam result, when the settings ask for it and the store has one.
pub fn result_video(video: &[u8], scrape_videos: bool) -> Option<&[u8]> {
    (scrape_videos && !video.is_empty()).then_some(video)
}

/// The pictures of a game on Steam and SteamGridDB.
pub struct Artwork<'a> {
    pub screenshot: &'a [u8],
    pub box_art: &'a [u8],
    pub logo: &'a [u8],
    pub fanart: &'a [u8],
}

pub struct ArtworkSettings<'a> {
    pub image_source: &'a [u8],
    pub box_source: &'a [u8],
    pub logo_source: &'a [u8],
    pub scrape_fanart: bool,
}

fn media_url<'a>(artwork: &Artwork<'a>, source: &[u8]) -> &'a [u8] {
    match source {
        b"ss" => artwork.screenshot,
        b"box-2D" => artwork.box_art,
        b"fanart" => artwork.fanart,
        _ => b"",
    }
}

/// The media of the result that the settings ask for, with their extension.
pub fn artwork_urls(
    artwork: &Artwork,
    settings: &ArtworkSettings,
) -> Vec<(crate::metadata::Id, Vec<u8>, Vec<u8>)> {
    let mut found = Vec::new();
    let mut add = |id, url: &[u8]| {
        if url.is_empty() {
            return;
        }
        let path = &url[..url
            .iter()
            .position(|&byte| byte == b'?')
            .unwrap_or(url.len())];
        let extension = crate::case::lower(crate::path::extension(path, true));
        found.push((id, url.to_vec(), extension));
    };
    add(
        crate::metadata::Id::Image,
        media_url(artwork, settings.image_source),
    );
    if settings.box_source != settings.image_source {
        add(
            crate::metadata::Id::Thumbnail,
            media_url(artwork, settings.box_source),
        );
    }
    if !settings.logo_source.is_empty() {
        add(crate::metadata::Id::Marquee, artwork.logo);
    }
    if settings.scrape_fanart {
        add(crate::metadata::Id::FanArt, artwork.fanart);
    }
    found
}

/// Whether the answer describes the games from a dependency: a search by name is answered by the store
/// with app ids, then a second request describes them.
pub fn uses_items_dependency(title: &[u8]) -> bool {
    !title.is_empty()
}

/// The apps of the answer to a search
pub fn search(json: &[u8], title: &[u8], keeps_others: bool, count: usize) -> Vec<u32> {
    let Ok(json) = Json::parse(json) else {
        return Vec::new();
    };
    let apps = View::root(&json).get("items").items().filter_map(|item| {
        let id = item.get("id").integer().filter(|&id: &u32| id != 0)?;
        let is_same = is_same_title(title, item.get("name").text());
        (item.get("type").text() == b"app").then_some((is_same, id))
    });
    choose(apps.collect(), keeps_others, count)
}

/// The ids of a search answer and the request that describes them, when it found any.
pub fn search_dependencies(
    response: &[u8],
    title: &[u8],
    is_manual: bool,
    locale: &[u8],
) -> (Vec<u32>, Option<Vec<u8>>) {
    if title.is_empty() {
        return (Vec::new(), None);
    }
    let ids = search(response, title, is_manual, search_count(is_manual));
    let url = (!ids.is_empty()).then(|| items_url(&ids, locale));
    (ids, url)
}

/// The question that asks the store to describe these apps
pub fn items_request(ids: &[u32], language: &str) -> String {
    let ids: Vec<_> = ids.iter().map(|id| format!("{{\"appid\":{id}}}")).collect();
    format!(
        "{{\"ids\":[{}],\"context\":{{\"language\":\"{language}\",\"country_code\":\"US\"}},\
         \"data_request\":{{\"include_assets\":true,\"include_release\":true,\"include_trailers\":true,\
         \"include_basic_info\":true,\"include_screenshots\":true,\"include_reviews\":true,\
         \"include_tag_count\":20}}}}",
        ids.join(",")
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn artwork_follows_the_settings() {
        let art = Artwork {
            screenshot: b"https://a/1.JPG?t=1",
            box_art: b"https://a/2.png",
            logo: b"https://a/3.webp",
            fanart: b"https://a/4.jpg",
        };
        let settings = ArtworkSettings {
            image_source: b"ss",
            box_source: b"box-2D",
            logo_source: b"marquee",
            scrape_fanart: true,
        };
        let urls = artwork_urls(&art, &settings);
        let ids: Vec<_> = urls.iter().map(|item| item.0).collect();
        assert_eq!(
            ids,
            [
                crate::metadata::Id::Image,
                crate::metadata::Id::Thumbnail,
                crate::metadata::Id::Marquee,
                crate::metadata::Id::FanArt
            ]
        );
        assert_eq!(urls[0].2, b".jpg");
        assert_eq!(urls[0].1, b"https://a/1.JPG?t=1");
        assert_eq!(urls[1].2, b".png");
        assert!(
            artwork_urls(
                &art,
                &ArtworkSettings {
                    image_source: b"ss",
                    box_source: b"ss",
                    logo_source: b"",
                    scrape_fanart: false,
                }
            )
            .len()
                == 1
        );
    }
    #[test]
    fn result_follows_the_settings() {
        let game = ResultGame {
            name: b"Game",
            description: b"Desc",
            developer: b"Dev",
            publisher: b"Pub",
            genre: b"Action",
            release_date: b"20200101T000000",
            players: b"1-4",
            rating: 0.85,
        };
        let fields = result_fields(&game, true, None);
        let ids: Vec<_> = fields.iter().map(|(id, _)| *id).collect();
        assert_eq!(
            ids,
            [
                crate::metadata::Id::Name,
                crate::metadata::Id::Desc,
                crate::metadata::Id::Developer,
                crate::metadata::Id::Publisher,
                crate::metadata::Id::Players,
                crate::metadata::Id::Rating,
                crate::metadata::Id::ReleaseDate,
                crate::metadata::Id::Genre
            ]
        );
        assert_eq!(fields[5].1, b"0.850000");
        let unknown = ResultGame {
            genre: b"",
            release_date: b"",
            rating: -1.0,
            ..game
        };
        let fields = result_fields(&unknown, true, None);
        assert_eq!(fields.len(), 6);
        assert_eq!(fields[5].1, b"-1");
        assert_eq!(result_fields(&unknown, true, None)[5].1, b"-1");
        assert_eq!(
            result_fields(
                &ResultGame {
                    rating: 0.5,
                    ..game
                },
                false,
                None
            )[5]
            .1,
            b"-1"
        );
        assert_eq!(result_video(b"v.mp4", true), Some(&b"v.mp4"[..]));
        assert_eq!(result_video(b"v.mp4", false), None);
        assert_eq!(result_video(b"", true), None);
    }

    #[test]
    fn launchers() {
        assert_eq!(app_id(b"620", b""), 620);
        assert_eq!(app_id(b"Portal 2", b" 620\n"), 620);
        assert_eq!(
            app_id(b"a", b"Exec=steam steam://rungameid/620\nIcon=1"),
            620
        );
        assert_eq!(app_id(b"a", b"steam://rungameid/13835058055282163712"), 0);
        assert_eq!(app_id(b"4294967296", b""), 0);
    }

    #[test]
    fn titles() {
        let is_same = |left: &str, right: &str| is_same_title(left.as_bytes(), right.as_bytes());
        assert!(is_same(
            "The Witcher 3 Wild Hunt",
            "The Witcher® 3: Wild Hunt — Remastered"
        ));
        assert!(is_same(
            "Ori & the Blind Forest",
            "ORI and the Blind Forest: Definitive Edition"
        ));
        assert!(is_same("Baldur's Gate III", "Baldur’s Gate 3"));
        assert!(!is_same("Portal", "Portal 2"));
        assert!(!is_same("", ""));
        assert_eq!(language(b"pt_BR"), "brazilian");
        assert_eq!(language(b"fr_CA"), "french");
    }

    #[test]
    fn launchers_and_queries() {
        assert!(is_launcher(b".STEAM"));
        assert!(is_launcher(b".url"));
        assert!(!is_launcher(b".exe"));
        assert_eq!(launcher_app_id(b".steam", b"620", b""), 620);
        assert_eq!(
            launcher_app_id(b".sh", b"620", b"steam://rungameid/620"),
            620
        );
        assert_eq!(
            launcher_app_id(b".exe", b"620", b"steam://rungameid/620"),
            0
        );
        assert_eq!(MAX_LAUNCHER_SIZE, 16384);
        let q = query(b"", b"Game_Name (USA)", b"", 0);
        assert_eq!((q.app_id, q.title.as_slice()), (0, &b"Game Name"[..]));
        let q = query(b"", b"620", b"Portal 2", 620);
        assert_eq!((q.app_id, q.title.as_slice()), (620, &b"Portal 2"[..]));
        let q = query(b"", b"620", b"620", 620);
        assert_eq!((q.app_id, q.title.as_slice()), (620, &b""[..]));
        let q = query(b" My_Game ", b"ignored", b"ignored", 99);
        assert_eq!((q.app_id, q.title.as_slice()), (0, &b"My Game"[..]));
        assert_eq!(MAX_MANUAL_RESULTS, 8);
        assert_eq!(search_count(false), 1);
        assert_eq!(search_count(true), 8);
        assert_eq!(
            search_url(b"a b&c"),
            b"https://store.steampowered.com/api/storesearch/?cc=US&l=english&term=a%20b%26c"
        );
        let items = items_url(&[10, 20], b"fr_FR");
        let text = String::from_utf8(items).unwrap();
        assert!(text.starts_with(
            "https://api.steampowered.com/IStoreBrowseService/GetItems/v1/?input_json="
        ));
        assert!(text.contains("french"));
        assert!(text.contains("%22appid%22%3A10"));
        assert_eq!(
            REQUEST_OPTIONS,
            RequestOptions {
                verify_ssl: true,
                accept_compressed: true
            }
        );
    }

    #[test]
    fn genres_in_results_follow_the_genre_file() {
        let file = std::env::temp_dir().join(format!("es-steam-genre-{}", std::process::id()));
        std::fs::write(
            &file,
            "<genres><genre><id>1</id><nom_en>Action</nom_en></genre><genre><id>3</id><nom_en>Shooter</nom_en><parent>1</parent></genre></genres>",
        )
        .unwrap();
        let genres = Genres::read(&file).unwrap();
        std::fs::remove_file(&file).unwrap();
        let game = ResultGame {
            name: b"N",
            description: b"D",
            developer: b"Dev",
            publisher: b"Pub",
            genre: b"Action",
            release_date: b"20200101T000000",
            players: b"1",
            rating: 0.5,
        };
        let fields = result_fields(&game, true, Some(&genres));
        assert_eq!(fields.last().unwrap().0, Id::GenreIds);
        assert_eq!(fields.last().unwrap().1, b"1");
        let unknown = ResultGame {
            genre: b"Unknown",
            ..game
        };
        let fields = result_fields(&unknown, true, Some(&genres));
        assert!(!fields.iter().any(|(id, _)| *id == Id::GenreIds));
        let no_file = ResultGame {
            genre: b"Action",
            ..game
        };
        let fields = result_fields(&no_file, true, None);
        assert!(!fields.iter().any(|(id, _)| *id == Id::GenreIds));
    }

    #[test]
    fn search_dependencies_of_a_title() {
        let json = br#"{"items":[{"id":620,"name":"Portal 2","type":"app"}]}"#;
        let (ids, url) = search_dependencies(json, b"Portal 2", false, b"fr_FR");
        assert_eq!(ids, [620]);
        let url = url.unwrap();
        assert!(String::from_utf8_lossy(&url).contains("french"));
        let (ids, url) = search_dependencies(json, b"Nothing", false, b"fr_FR");
        assert!(ids.is_empty());
        assert_eq!(url, None);
        let (ids, url) = search_dependencies(json, b"", false, b"fr_FR");
        assert!(ids.is_empty());
        assert_eq!(url, None);
        let (ids, url) = search_dependencies(json, b"Portal 2", true, b"en_US");
        assert_eq!(ids, [620]);
        assert!(url.is_some());
    }

    #[test]
    fn automatic_search_count() {
        let json = br#"{"items":[{"id":1,"name":"Game","type":"app"},{"id":2,"name":"Other","type":"app"}]}"#;
        let one = search_auto(json, b"Game", false);
        assert_eq!(one, [1]);
        let manual = search_auto(json, b"Game", true);
        assert_eq!(manual, [1, 2]);
    }

    #[test]
    fn items_answer_depends_on_the_search_title() {
        assert!(!uses_items_dependency(b""));
        assert!(uses_items_dependency(b"Portal 2"));
    }

    #[test]
    fn supported_platforms() {
        assert!(supports_platform(true, false));
        assert!(supports_platform(false, true));
        assert!(!supports_platform(false, false));
    }
}
