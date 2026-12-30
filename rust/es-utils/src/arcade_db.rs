//! The answers of `ArcadeDB`.

use crate::json::Json;
use crate::json_view::View;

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

fn media_index(source: &[u8]) -> Option<usize> {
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
}
