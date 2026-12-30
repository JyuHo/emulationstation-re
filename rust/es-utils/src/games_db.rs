//! The answers of `TheGamesDB`. A field that is missing or wrong is left out, and the others are kept.

use crate::json::Json;
use crate::json_view::View;
use crate::text::until_zero;
use std::borrow::Cow;
use std::collections::HashMap;

/// What an answer names with numbers
#[derive(Clone, Copy)]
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
}
