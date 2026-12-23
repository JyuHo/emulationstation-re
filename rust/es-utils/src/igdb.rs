//! The answers of `IGDB`, that are lists of games.

use crate::json::Json;
use crate::json_view::View;

/// What is wrong with an answer that should have games
#[derive(Debug, PartialEq)]
pub enum Problem {
    Unreadable(&'static str),
    NoGames,
}

#[derive(Debug, Default, PartialEq)]
pub struct Game {
    pub name: Vec<u8>,
    pub description: Vec<u8>,
    pub developer: Vec<u8>,
    pub publisher: Vec<u8>,
    /// Addresses of pictures
    pub cover: Vec<u8>,
    pub screenshot: Vec<u8>,
    pub fan_art: Vec<u8>,
}

/// The key for the next requests
pub fn token(json: &[u8]) -> Vec<u8> {
    let json = Json::parse(json).unwrap_or_default();
    View::root(&json).field("access_token").to_vec()
}

pub fn check(json: &[u8]) -> Result<(), Problem> {
    let json = Json::parse(json).map_err(Problem::Unreadable)?;
    let count = View::root(&json).items().len();
    if count == 0 {
        Err(Problem::NoGames)
    } else {
        Ok(())
    }
}

/// The address of the first picture that has one. The size is a name of the site.
fn picture<'a>(mut pictures: impl Iterator<Item = View<'a>>, size: &str) -> Vec<u8> {
    let id =
        pictures.find_map(|picture| Some(picture.field("image_id")).filter(|id| !id.is_empty()));
    let start = format!("https://images.igdb.com/igdb/image/upload/{size}/");
    id.map(|id| [start.as_bytes(), id, b".jpg"].concat())
        .unwrap_or_default()
}

/// The last company with this role
fn company(game: View, role: &str) -> Vec<u8> {
    let companies = game.get("involved_companies").items();
    let names = companies.filter(|company| company.get(role).is_true());
    let names = names.map(|company| company.get("company").field("name"));
    names
        .filter(|name| !name.is_empty())
        .last()
        .unwrap_or_default()
        .to_vec()
}

pub fn games(json: &[u8]) -> Vec<Game> {
    let json = Json::parse(json).unwrap_or_default();
    let games = View::root(&json).items().filter(|game| game.is_object());
    let game = |game: View| Game {
        name: game.field("name").to_vec(),
        description: game.field("summary").to_vec(),
        developer: company(game, "developer"),
        publisher: company(game, "publisher"),
        cover: picture(std::iter::once(game.get("cover")), "t_original"),
        screenshot: picture(game.get("screenshots").items(), "t_screenshot_huge"),
        fan_art: picture(game.get("artworks").items(), "t_1080p"),
    };
    games.map(game).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_game() {
        let json = br#"[{"name":"A","involved_companies":[{"developer":true,"publisher":false,"company":{"name":"D"}},
            {"developer":true,"company":7},{"publisher":true,"company":{"name":"P"}}],
            "cover":{"image_id":"co1"},"screenshots":[null,{"image_id":"sc1"},{"image_id":"sc2"}],"artworks":{}},3]"#;
        assert_eq!(check(json), Ok(()));
        let games = games(json);
        assert_eq!(games.len(), 1);
        assert_eq!(
            (&games[0].developer[..], &games[0].publisher[..]),
            (&b"D"[..], &b"P"[..])
        );
        assert_eq!(
            games[0].cover,
            b"https://images.igdb.com/igdb/image/upload/t_original/co1.jpg"
        );
        assert!(games[0].screenshot.ends_with(b"/t_screenshot_huge/sc1.jpg"));
        assert_eq!(games[0].fan_art, b"");
    }

    #[test]
    fn wrong_answers() {
        for wrong in ["[]", "{}", "null", r#"{"message":"Unauthorized"}"#] {
            assert_eq!(check(wrong.as_bytes()), Err(Problem::NoGames), "{wrong}");
        }
        assert!(matches!(check(b"<html>"), Err(Problem::Unreadable(_))));
        assert_eq!(token(br#"{"access_token":"abc"}"#), b"abc");
        assert_eq!(token(b"[]"), b"");
    }
}
