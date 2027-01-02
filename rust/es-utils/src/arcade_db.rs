//! The answers of `ArcadeDB`.

use crate::genre::Genres;
use crate::json::Json;
use crate::json_view::View;
use crate::metadata::without_spaces;
use crate::scraper_result::{DateHost, Field};
use crate::text::{remove_parenthesis, replace};

/// Whether a system can be scraped: arcade, Neo Geo and LCD games, but not TeknoParrot.
pub fn supports_platform(
    has_system: bool,
    system_name: &[u8],
    has_arcade: bool,
    has_neogeo: bool,
    has_lcd_games: bool,
) -> bool {
    has_system && system_name != b"teknoparrot" && (has_arcade || has_neogeo || has_lcd_games)
}

/// The address of the scraper of ArcadeDB.
pub const API_URL: &str = "https://adb.arcadeitalia.net";

fn url_encode(value: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    crate::http::encode(value, |piece| out.extend_from_slice(piece));
    out
}

/// The name searched: the override or the file name without its notes, then without spaces and dots.
pub fn clean_name(name_override: &[u8], stem: &[u8]) -> Vec<u8> {
    let name = if name_override.is_empty() {
        remove_parenthesis(stem)
    } else {
        name_override.to_vec()
    };
    let mut without_spaces = Vec::with_capacity(name.len());
    replace(&name, b" ", b"", |piece| {
        without_spaces.extend_from_slice(piece)
    });
    let mut without_dots = Vec::with_capacity(without_spaces.len());
    replace(&without_spaces, b".", b"", |piece| {
        without_dots.extend_from_slice(piece)
    });
    without_dots
}

/// The search request of a game.
pub fn search_url(name_override: &[u8], stem: &[u8]) -> Vec<u8> {
    let mut url = API_URL.as_bytes().to_vec();
    url.extend(b"/service_scraper.php?ajax=query_mame&lang=en&use_parent=1&game_name=");
    url.extend(url_encode(&clean_name(name_override, stem)));
    url
}
/// The oldest version of the answers that has everything
const RELEASE: i32 = 4;

/// What is wrong with an answer that should have games
#[derive(Debug, PartialEq)]
pub enum Problem {
    Unreadable(&'static str),
    WrongRelease,
    NoGames,
}

/// The fields of the medias. The first one that is there is the right one.
const MEDIAS: [&[&str]; 5] = [
    &["url_image_ingame"],
    &["url_image_title"],
    &["url_image_flyer"],
    &["url_image_marquee"],
    &["url_video_shortplay", "url_video_shortplay_hd"],
];

#[derive(Debug, Default, PartialEq)]
pub struct Game {
    pub name: Vec<u8>,
    pub description: Vec<u8>,
    pub year: Vec<u8>,
    pub manufacturer: Vec<u8>,
    pub genre: Vec<u8>,
    pub players: String,
    /// The addresses, in the order of `MEDIAS`
    pub medias: [Vec<u8>; MEDIAS.len()],
}

pub fn check(json: &[u8]) -> Result<(), Problem> {
    let json = Json::parse(json).map_err(Problem::Unreadable)?;
    let root = View::root(&json);
    let release: Option<i32> = root.get("release").integer();
    if release.is_none_or(|release| release < RELEASE) {
        Err(Problem::WrongRelease)
    } else if !root.get("result").is_array() {
        Err(Problem::NoGames)
    } else {
        Ok(())
    }
}

/// The first of these fields that has a text, even an empty one
fn first(game: View, names: &[&str]) -> Option<Vec<u8>> {
    let name = names.iter().find(|name| game.get(name).is_text())?;
    Some(game.field(name).to_vec())
}

/// The games that have a name
pub fn games(json: &[u8], prefers_short_names: bool) -> Vec<Game> {
    let json = Json::parse(json).unwrap_or_default();
    let names = ["short_title", "title"];
    let names = if prefers_short_names {
        &names[..]
    } else {
        &names[1..]
    };
    let game = |game: View| {
        let players: Option<i32> = game.get("players").integer();
        Some(Game {
            name: first(game, names)?,
            description: game.field("history").to_vec(),
            year: game.field("year").to_vec(),
            manufacturer: game.field("manufacturer").to_vec(),
            genre: game.field("genre").to_vec(),
            players: players
                .map(|players| players.to_string())
                .unwrap_or_default(),
            medias: MEDIAS.map(|names| first(game, names).unwrap_or_default()),
        })
    };
    let games = View::root(&json).get("result").items();
    games.filter_map(game).collect()
}

pub fn media_index(source: &[u8]) -> Option<usize> {
    Some(match source {
        b"ss" | b"mixrbv" | b"mixrbv1" | b"mixrbv2" => 0,
        b"sstitle" => 1,
        b"box-2D" | b"box-3D" => 2,
        b"wheel" | b"wheel-hd" | b"marquee" => 3,
        b"video" => 4,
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
}

/// The media of the result that the settings ask for, with the format the old code gave.
pub fn result_media<'a>(
    medias: &[&'a [u8]],
    settings: &MediaSettings,
) -> Vec<(crate::metadata::Id, &'a [u8], &'a [u8])> {
    use crate::metadata::Id;
    let mut result = Vec::new();
    let mut add = |id, source: &[u8], format: &'static [u8]| {
        let url = find_media(medias, source);
        if !url.is_empty() {
            result.push((id, url, format));
        }
    };
    add(Id::Image, settings.image_source, b".png");
    if !settings.thumb_source.is_empty() && settings.thumb_source != settings.image_source {
        add(Id::Thumbnail, settings.thumb_source, b".png");
    }
    if !settings.logo_source.is_empty() {
        add(Id::Marquee, settings.logo_source, b".png");
    }
    if settings.scrape_title_shot {
        add(Id::TitleShot, b"sstitle", b".png");
    }
    if settings.scrape_videos {
        add(Id::Video, b"video", b"");
    }
    result
}

/// The metadata fields and medias of a result of ArcadeDB.
pub struct ResultData {
    pub fields: Vec<Field>,
    pub medias: Vec<(crate::metadata::Id, Vec<u8>, Vec<u8>)>,
}

pub fn result(
    game: &Game,
    settings: &MediaSettings,
    genres: Option<&Genres>,
    host: &(impl DateHost + ?Sized),
) -> ResultData {
    use crate::metadata::Id;
    let mut fields: Vec<Field> = vec![
        (Id::Name, game.name.clone()),
        (Id::Desc, game.description.clone()),
    ];
    if !game.year.is_empty() {
        let (date, _valid) = host.date(&game.year, b"%Y");
        fields.push((Id::ReleaseDate, date));
    }
    fields.push((Id::Developer, game.manufacturer.clone()));
    fields.push((Id::Publisher, game.manufacturer.clone()));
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

    let medias_ref: [&[u8]; 5] = std::array::from_fn(|index| &game.medias[index][..]);
    let medias = result_media(&medias_ref, settings)
        .into_iter()
        .map(|(id, url, format)| (id, url.to_vec(), format.to_vec()))
        .collect::<Vec<_>>();
    ResultData { fields, medias }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_game() {
        let json =
            br#"{"release":4,"result":[{"title":"Long","short_title":"S","year":"1991","players":2,
            "url_image_title":"t","url_video_shortplay_hd":"v"},{"short_title":"No title"},null]}"#;
        assert_eq!(check(json), Ok(()));
        let long = games(json, false);
        assert_eq!(long.len(), 1);
        assert_eq!(
            (&long[0].name[..], &long[0].players[..]),
            (&b"Long"[..], "2")
        );
        assert_eq!(long[0].medias, [&b""[..], b"t", b"", b"", b"v"]);
        assert_eq!(games(json, true)[1].name, b"No title");
    }

    #[test]
    fn media_follow_the_settings() {
        let medias: [&[u8]; 5] = [b"s.png", b"t.png", b"f.png", b"m.png", b"v.mp4"];
        let settings = MediaSettings {
            image_source: b"ss",
            thumb_source: b"box-2D",
            logo_source: b"wheel",
            scrape_title_shot: true,
            scrape_videos: true,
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
                crate::metadata::Id::Video
            ]
        );
        assert_eq!(result[0].1, b"s.png");
        assert_eq!(result[0].2, b".png");
        assert_eq!(result[4].2, b"");
        let same = MediaSettings {
            image_source: b"ss",
            thumb_source: b"ss",
            logo_source: b"",
            scrape_title_shot: false,
            scrape_videos: false,
        };
        assert_eq!(result_media(&medias, &same).len(), 1);
    }

    #[test]
    fn wrong_answers() {
        for wrong in [
            "[]",
            "null",
            r#"{"release":3,"result":[]}"#,
            r#"{"release":"4"}"#,
        ] {
            assert_eq!(
                check(wrong.as_bytes()),
                Err(Problem::WrongRelease),
                "{wrong}"
            );
        }
        assert_eq!(
            check(br#"{"release":4,"result":{}}"#),
            Err(Problem::NoGames)
        );
        assert!(matches!(check(b"<html>"), Err(Problem::Unreadable(_))));
    }

    #[test]
    fn search_urls() {
        assert_eq!(clean_name(b"", b"Game (USA) [!]"), b"Game");
        assert_eq!(clean_name(b"", b"Game (USA) [!].zip"), b"Gamezip");
        assert_eq!(clean_name(b"My Game.zip", b"ignored"), b"MyGamezip");
        assert_eq!(
            search_url(b"", b"Pac Man (World)"),
            b"https://adb.arcadeitalia.net/service_scraper.php?ajax=query_mame&lang=en&use_parent=1&game_name=PacMan"
        );
        assert_eq!(
            String::from_utf8(search_url(b"a b/c", b"")).unwrap(),
            "https://adb.arcadeitalia.net/service_scraper.php?ajax=query_mame&lang=en&use_parent=1&game_name=ab%2Fc"
        );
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
            year: b"1991".to_vec(),
            manufacturer: b"M".to_vec(),
            genre: b"Action".to_vec(),
            players: "2".into(),
            medias: [
                b"s.png".to_vec(),
                b"".to_vec(),
                b"".to_vec(),
                b"".to_vec(),
                b"".to_vec(),
            ],
        };
        let settings = MediaSettings {
            image_source: b"ss",
            thumb_source: b"",
            logo_source: b"",
            scrape_title_shot: false,
            scrape_videos: false,
        };
        let genre_file =
            std::env::temp_dir().join(format!("es-arcade-genre-{}", std::process::id()));
        std::fs::write(
            &genre_file,
            "<genres><genre><id>1</id><nom_en>Action</nom_en></genre><genre><id>3</id><nom_en>Shooter</nom_en><parent>1</parent></genre></genres>",
        )
        .unwrap();
        let genres = Genres::read(&genre_file).unwrap();
        std::fs::remove_file(&genre_file).unwrap();

        let found = result(&game, &settings, Some(&genres), &FakeDate);
        let ids: Vec<_> = found.fields.iter().map(|(id, _)| *id).collect();
        assert_eq!(
            ids,
            [
                crate::metadata::Id::Name,
                crate::metadata::Id::Desc,
                crate::metadata::Id::ReleaseDate,
                crate::metadata::Id::Developer,
                crate::metadata::Id::Publisher,
                crate::metadata::Id::Genre,
                crate::metadata::Id::GenreIds,
                crate::metadata::Id::Players,
                crate::metadata::Id::Rating,
            ]
        );
        assert_eq!(found.fields[2].1, b"1991|%Y");
        assert_eq!(found.fields[6].1, b"1"); // sorted as a set of numbers, as the old code did
        assert_eq!(found.medias.len(), 1);
        assert_eq!(found.medias[0].2, b".png");

        let no_year = Game {
            year: Vec::new(),
            ..Game {
                name: game.name.clone(),
                description: game.description.clone(),
                year: Vec::new(),
                manufacturer: game.manufacturer.clone(),
                genre: game.genre.clone(),
                players: game.players.clone(),
                medias: game.medias.clone(),
            }
        };
        let found = result(&no_year, &settings, None, &FakeDate);
        assert!(!found
            .fields
            .iter()
            .any(|(id, _)| *id == crate::metadata::Id::ReleaseDate));
        assert!(!found
            .fields
            .iter()
            .any(|(id, _)| *id == crate::metadata::Id::GenreIds));
        let no_genre = Game {
            genre: Vec::new(),
            ..Game {
                name: game.name.clone(),
                description: game.description.clone(),
                year: game.year.clone(),
                manufacturer: game.manufacturer.clone(),
                genre: Vec::new(),
                players: game.players.clone(),
                medias: game.medias.clone(),
            }
        };
        let found = result(&no_genre, &settings, Some(&genres), &FakeDate);
        assert!(!found
            .fields
            .iter()
            .any(|(id, _)| *id == crate::metadata::Id::Genre));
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
            (b"box-3D", Some(2)),
            (b"wheel", Some(3)),
            (b"wheel-hd", Some(3)),
            (b"marquee", Some(3)),
            (b"video", Some(4)),
            (b"", None),
            (b"other", None),
        ];
        for (source, expected) in sources {
            assert_eq!(media_index(source), expected, "{source:?}");
        }
    }

    #[test]
    fn supported_platforms() {
        assert!(supports_platform(true, b"arcade", true, false, false));
        assert!(supports_platform(true, b"neogeo", false, true, false));
        assert!(supports_platform(true, b"lcd", false, false, true));
        assert!(!supports_platform(true, b"teknoparrot", true, true, true));
        assert!(!supports_platform(false, b"arcade", true, true, true));
        assert!(!supports_platform(true, b"nes", false, false, false));
    }
}
