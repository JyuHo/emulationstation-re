//! The answers of `HfsDB`.

use crate::json::Json;
use crate::json_view::View;
use crate::text::replace;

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

fn media_index(source: &[u8]) -> Option<usize> {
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

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_game() {
        let json = br#"{"count":1,"results":[{"system":{"id":7},"name_en":"A","name_fr":"B","description_en":"C",
            "released_at_US":"1994-03-19T00:00:00","metadata":[{"name":"players","value":"+ de 2 joueurs"},
            {"name":"editor","value":"Sega"},{"name":"genre","value":""},{"name":"genre"},null],
            "medias":[{"type":"screenshot","file":"s"},{"type":"screenshot","file":"t","description":"title"},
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
        assert_eq!(medias, ["t", "t", "b", "", "", "", "", "", "", "b"]);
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
}
