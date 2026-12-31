//! The answers of `IGDB`, that are lists of games.

use crate::json::Json;
use crate::json_view::View;
use crate::text::{remove_parenthesis, split};

/// The address of the token of Twitch.
pub const TOKEN_URL: &str = "https://id.twitch.tv/oauth2/token";
/// The address of the games of IGDB.
pub const API_URL: &str = "https://api.igdb.com/v4/games";
/// The fields asked with a search.
const SEARCH_FIELDS: &str = "fields id, name, platforms.name, genres.name, game_modes.name, multiplayer_modes.offlinemax, release_dates.date, release_dates.region, release_dates.platform, cover.*, screenshots.*, artworks.*, url, summary, aggregated_rating, involved_companies.company.name, involved_companies.developer, involved_companies.publisher ;";

/// The headers of the request for a token.
pub fn token_headers() -> [&'static [u8]; 1] {
    [b"Content-Type: application/x-www-form-urlencoded"]
}

/// The headers of a request for games, with the key of the player and the token.
pub fn request_headers(client_id: &[u8], token: &[u8]) -> Vec<Vec<u8>> {
    vec![
        [b"Client-ID: ".as_slice(), client_id].concat(),
        [b"Authorization: Bearer ".as_slice(), token].concat(),
        b"ContentType: text/plain".to_vec(),
        b"Accept: application/json".to_vec(),
    ]
}

/// The body of the request for a token. Nothing when a key is empty.
pub fn token_request(client_id: &[u8], secret: &[u8]) -> Option<Vec<u8>> {
    if client_id.is_empty() || secret.is_empty() {
        return None;
    }
    Some(
        [
            b"client_id=".as_slice(),
            client_id,
            b"&client_secret=",
            secret,
            b"&grant_type=client_credentials",
        ]
        .concat(),
    )
}

fn search_query(clean_name: &[u8], platform: Option<&[u8]>) -> Vec<u8> {
    let mut query = SEARCH_FIELDS.as_bytes().to_vec();
    query.extend(b" search \"");
    query.extend(clean_name);
    query.extend(b"\";");
    // The old expression `data += search + data += limit` repeated the fields before the limit.
    query.extend(SEARCH_FIELDS.as_bytes());
    query.extend(b" limit 10;");
    if let Some(platform) = platform {
        query.extend(b" where release_dates.platform = ");
        query.extend(platform);
        query.push(b';');
    }
    query
}

/// The name searched: the override, or else the file name without its notes.
pub fn clean_name(name_override: &[u8], stem: &[u8]) -> Vec<u8> {
    if name_override.is_empty() {
        remove_parenthesis(stem)
    } else {
        name_override.to_vec()
    }
}

/// The bodies of the requests of a game: one per platform number, or one without a platform.
pub fn search_queries(
    name_override: &[u8],
    stem: &[u8],
    platform_numbers: &[&[u8]],
) -> Vec<Vec<u8>> {
    let clean = clean_name(name_override, stem);
    let mut queries = Vec::new();
    for numbers in platform_numbers {
        split(numbers, b',', true, |platform| {
            queries.push(search_query(&clean, Some(platform)));
        });
    }
    if queries.is_empty() {
        queries.push(search_query(&clean, None));
    }
    queries
}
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

/// The metadata of the result: the name, the description, the rating, the developer and the publisher.
pub fn result_fields<'a>(
    name: &'a [u8],
    description: &'a [u8],
    developer: &'a [u8],
    publisher: &'a [u8],
) -> [(crate::metadata::Id, &'a [u8]); 5] {
    use crate::metadata::Id;
    [
        (Id::Name, name),
        (Id::Desc, description),
        (Id::Rating, b"-1"),
        (Id::Developer, developer),
        (Id::Publisher, publisher),
    ]
}

/// The pictures of the result that the settings ask for.
pub fn result_media<'a>(
    cover: &'a [u8],
    screenshot: &'a [u8],
    fan_art: &'a [u8],
    scrape_fanart: bool,
) -> Vec<(crate::metadata::Id, &'a [u8])> {
    use crate::metadata::Id;
    let mut medias = Vec::new();
    if !cover.is_empty() {
        medias.push((Id::Thumbnail, cover));
    }
    if !screenshot.is_empty() {
        medias.push((Id::Image, screenshot));
    }
    if !fan_art.is_empty() && scrape_fanart {
        medias.push((Id::FanArt, fan_art));
    }
    medias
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
    fn result_follows_the_settings() {
        let games = games(
            br#"[{"name":"A","summary":"B","involved_companies":[{"developer":true,"company":{"name":"D"}},{"publisher":true,"company":{"name":"P"}}],
            "cover":{"image_id":"co1"},"screenshots":[{"image_id":"sc1"}],"artworks":[{"image_id":"fa1"}]}]"#,
        );
        let game = &games[0];
        let fields = result_fields(
            &game.name,
            &game.description,
            &game.developer,
            &game.publisher,
        );
        let ids: Vec<_> = fields.iter().map(|(id, _)| *id).collect();
        assert_eq!(
            ids,
            [
                crate::metadata::Id::Name,
                crate::metadata::Id::Desc,
                crate::metadata::Id::Rating,
                crate::metadata::Id::Developer,
                crate::metadata::Id::Publisher
            ]
        );
        assert_eq!(fields[2].1, b"-1");
        let with_fanart = result_media(&game.cover, &game.screenshot, &game.fan_art, true);
        let ids: Vec<_> = with_fanart.iter().map(|(id, _)| *id).collect();
        assert_eq!(
            ids,
            [
                crate::metadata::Id::Thumbnail,
                crate::metadata::Id::Image,
                crate::metadata::Id::FanArt
            ]
        );
        assert_eq!(
            result_media(&game.cover, &game.screenshot, &game.fan_art, false).len(),
            2
        );
        let none = result_media(b"", b"", b"", true);
        assert!(none.is_empty());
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

    #[test]
    fn token_and_queries() {
        assert_eq!(token_request(b"", b"secret"), None);
        assert_eq!(token_request(b"id", b""), None);
        assert_eq!(
            token_request(b"id", b"secret").unwrap(),
            b"client_id=id&client_secret=secret&grant_type=client_credentials"
        );
        assert_eq!(TOKEN_URL, "https://id.twitch.tv/oauth2/token");
        assert_eq!(API_URL, "https://api.igdb.com/v4/games");
        let queries = search_queries(b"", b"Game (USA)", &[]);
        assert_eq!(queries.len(), 1);
        let text = String::from_utf8(queries[0].clone()).unwrap();
        assert!(text.starts_with("fields id, name, "));
        assert!(text.contains(" search \"Game\";fields id, name, "));
        assert!(text.ends_with(" limit 10;"));
        assert!(!text.contains("where release_dates"));
        let numbers: [&[u8]; 2] = [b"12,34", b""];
        let queries = search_queries(b"My Game", b"ignored", &numbers);
        assert_eq!(queries.len(), 2);
        assert!(String::from_utf8(queries[0].clone())
            .unwrap()
            .contains(" search \"My Game\";"));
        assert!(String::from_utf8(queries[0].clone())
            .unwrap()
            .ends_with(" where release_dates.platform = 12;"));
        assert!(String::from_utf8(queries[1].clone())
            .unwrap()
            .ends_with(" where release_dates.platform = 34;"));
        let empty_numbers: [&[u8]; 1] = [b","];
        let fallback = search_queries(b"G", b"", &empty_numbers);
        assert_eq!(fallback.len(), 1);
        assert!(!String::from_utf8(fallback[0].clone())
            .unwrap()
            .contains("where"));
    }

    #[test]
    fn headers_of_requests() {
        assert_eq!(
            token_headers(),
            [b"Content-Type: application/x-www-form-urlencoded".as_slice()]
        );
        assert_eq!(
            request_headers(b"id", b"token"),
            [
                b"Client-ID: id".to_vec(),
                b"Authorization: Bearer token".to_vec(),
                b"ContentType: text/plain".to_vec(),
                b"Accept: application/json".to_vec(),
            ]
        );
    }
}
