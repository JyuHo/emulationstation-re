//! The answers of `SteamGridDB`, that are `{ "success": true, "data": ... }`.

use crate::json::Json;
use crate::json_view::View;
use crate::steam::{choose, is_same_title};
use crate::text::trim;

#[derive(Clone, Copy, PartialEq, Eq)]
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
}
