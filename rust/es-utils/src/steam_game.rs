//! What the Steam store says of the games. Every field can be missing.

use crate::json::Json;
use crate::json_view::View;
use crate::text::{find, replace};
use crate::time::{days_in_month, days_in_year};

const ASSETS: &str = "https://shared.akamai.steamstatic.com/store_item_assets/";
const TRAILERS: &str = "https://video.akamai.steamstatic.com/store_trailers/";

#[derive(Debug, Default, PartialEq)]
pub struct Game {
    pub app_id: u32,
    pub name: Vec<u8>,
    pub description: Vec<u8>,
    pub developer: Vec<u8>,
    pub publisher: Vec<u8>,
    /// Names of `resources/genres.xml`, separated by commas
    pub genre: Vec<u8>,
    /// `YYYYMMDDT000000`
    pub release_date: Vec<u8>,
    /// Only known for a game with one player
    pub players: Vec<u8>,
    /// The part of the reviews that are good, from 0 to 1
    pub rating: Option<f32>,
    pub screenshot: Vec<u8>,
    pub cover: Vec<u8>,
    pub logo: Vec<u8>,
    pub fan_art: Vec<u8>,
    /// A short clip without sound
    pub video: Vec<u8>,
}

fn without(text: &[u8], what: &str) -> Vec<u8> {
    let mut out = Vec::with_capacity(text.len());
    replace(text, what.as_bytes(), b"", |piece| out.extend(piece));
    out
}

fn names(list: View) -> Vec<u8> {
    let names = list.items().map(|item| item.get("name").text());
    let names: Vec<_> = names.filter(|name| !name.is_empty()).collect();
    names.join(&b", "[..])
}

/// Steam has no genre in this answer, only the tags of the players, the most used first.
fn genres(tags: View) -> Vec<u8> {
    let mut genres = Vec::new();
    for tag in tags.items() {
        let genre = match tag.integer().unwrap_or(0) {
            9 => "Strategy",
            19 | 4106 | 42804 => "Action",
            21 => "Adventure",
            122 => "Role Playing Game",
            597 => "Casual Game",
            599 => "Simulation",
            699 => "Racing",
            701 => "Sports",
            1621 => "Music",
            1625 | 1628 | 5379 | 5395 => "Platform",
            1646 | 4158 => "Beat'em Up",
            1663 | 1774 | 3814 => "Shooter",
            1664 => "Puzzle-Game",
            1666 => "Cards",
            1698 => "Point and Click",
            1743 | 4736 | 6506 => "Fighting",
            1752 => "Rhythm",
            1770 => "Board game",
            3799 => "Visual Novel",
            3978 => "Survival Horror",
            4231 | 29482 => "Action RPG",
            4255 => "Shoot'em Up",
            4328 => "Build And Management",
            4434 => "Japanese RPG",
            6621 => "Pinball",
            21725 => "Tactical RPG",
            _ => continue,
        };
        if genres.len() < 2 && !genres.contains(&genre) {
            genres.push(genre);
        }
    }
    genres.join(", ").into_bytes()
}

/// The day of a number of seconds since 1970, if its year has four digits
fn day(seconds: i64) -> Option<String> {
    let mut days = i32::try_from(seconds / 86400).ok()?;
    let mut year = 1970;
    while days >= days_in_year(year) {
        days -= days_in_year(year);
        year += 1;
        if year > 9999 {
            return None;
        }
    }
    let mut month = 1;
    while days >= days_in_month(year, month) {
        days -= days_in_month(year, month);
        month += 1;
    }
    Some(format!("{year}{month:02}{:02}T000000", days + 1))
}

fn release_date(release: View) -> Vec<u8> {
    if release.get("is_coming_soon").is_true() {
        return Vec::new();
    }
    // the first one is there for the games that are older than their release on Steam
    let fields = ["original_release_date", "steam_release_date"];
    let mut dates = fields.iter().filter_map(|field| {
        let seconds = release
            .get(field)
            .integer()
            .filter(|&seconds| seconds > 0)?;
        day(seconds)
    });
    dates.next().unwrap_or_default().into_bytes()
}

fn is_for_one_player(categories: View) -> bool {
    let mut players = categories.get("supported_player_categoryids").items();
    players.len() == 1 && players.next().and_then(View::integer) == Some(2)
}

fn rating(reviews: View) -> Option<f32> {
    let summary = reviews.get("summary_filtered");
    let count: i32 = summary.get("review_count").integer()?;
    let percent: u8 = summary.get("percent_positive").integer()?;
    (count >= 10 && percent <= 100).then(|| f32::from(percent) / 100.0)
}

/// An address on a host of Steam. None for a path that could lead somewhere else.
fn address(host: &str, path: &[u8]) -> Option<Vec<u8>> {
    let is_known = |byte: &u8| byte.is_ascii_alphanumeric() || b"_-./?=&%".contains(byte);
    let is_safe = path.first().is_some_and(|&first| first != b'/')
        && find(path, b"..", 0).is_none()
        && path.iter().all(is_known);
    is_safe.then(|| [host.as_bytes(), path].concat())
}

/// The address of the first of these pictures that is there
fn asset(assets: View, fields: [&str; 2]) -> Vec<u8> {
    const NAME: &[u8] = b"${FILENAME}";
    let format = assets.get("asset_url_format").text();
    let Some(position) = find(format, NAME, 0) else {
        return Vec::new();
    };
    let (start, end) = (&format[..position], &format[position + NAME.len()..]);
    let files = fields.iter().map(|field| assets.get(field).text());
    let mut addresses = files
        .filter(|file| !file.is_empty())
        .filter_map(|file| address(ASSETS, &[start, file, end].concat()));
    addresses.next().unwrap_or_default()
}

/// The full HD version of the first picture: `ss_<hash>.jpg` is the original
fn screenshot(screenshots: View) -> Option<Vec<u8>> {
    let picture = screenshots.get("all_ages_screenshots").items().next()?;
    let path = picture.get("filename").text();
    let position = find(path, b".jpg", 0)?;
    let mut picture = address(ASSETS, path)?;
    let position = ASSETS.len() + position;
    picture.splice(position..position, *b".1920x1080");
    Some(picture)
}

fn video(trailers: View) -> Option<Vec<u8>> {
    let trailer = trailers.get("highlights").items().next()?;
    let mut clips = trailer.get("microtrailer").items();
    clips.find_map(|clip| {
        let address = address(TRAILERS, clip.get("filename").text())?;
        (clip.get("type").text() == b"video/mp4").then_some(address)
    })
}

fn read_game(item: View, app_id: u32) -> Game {
    let info = item.get("basic_info");
    let assets = item.get("assets");
    let name = without(item.get("name").text(), "\u{2122}");
    let players = if is_for_one_player(item.get("categories")) {
        "1"
    } else {
        ""
    };
    Game {
        app_id,
        name: without(&name, "\u{AE}"),
        description: without(info.get("short_description").text(), "\r"),
        developer: names(info.get("developers")),
        publisher: names(info.get("publishers")),
        genre: genres(item.get("tagids")),
        release_date: release_date(item.get("release")),
        players: players.into(),
        rating: rating(item.get("reviews")),
        screenshot: screenshot(item.get("screenshots")).unwrap_or_default(),
        cover: asset(assets, ["library_capsule_2x", "library_capsule"]),
        // the answer does not have it, but its address is always the same. A missing one is only skipped
        logo: format!("{ASSETS}steam/apps/{app_id}/logo.png").into_bytes(),
        // 1920 pixels wide, the other one 3840
        fan_art: asset(assets, ["library_hero", "library_hero_2x"]),
        video: video(item.get("trailers")).unwrap_or_default(),
    }
}

/// The games of an answer, in the order of `ids`. The unknown apps, the DLC and the music are left out.
pub fn games(json: &[u8], ids: &[u32]) -> Vec<Game> {
    let Ok(json) = Json::parse(json) else {
        return Vec::new();
    };
    let items = View::root(&json).get("response").get("store_items");
    let is_game = |item: &View| {
        let is_other = matches!(item.get("type").integer(), Some(4 | 11));
        item.get("success").integer() == Some(1) && !is_other
    };
    let game = |&id: &u32| {
        let mut found = items.items().filter(is_game);
        let item = found.find(|item| item.get("appid").integer() == Some(id))?;
        Some(read_game(item, id)).filter(|game| !game.name.is_empty())
    };
    ids.iter().filter_map(game).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn dates() {
        let day = |seconds| day(seconds).unwrap_or_default();
        assert_eq!(day(1), "19700101T000000");
        assert_eq!(day(1_645_744_078), "20220224T000000");
        assert_eq!(day(951_782_400), "20000229T000000");
        assert_eq!(day(253_402_300_799), "99991231T000000");
        assert_eq!(day(253_402_300_800), "");
        assert_eq!(day(i64::MAX), "");
    }

    #[test]
    fn a_name_is_enough() {
        let json = br#"{"response":{"store_items":[{"appid":1,"success":1,"name":"A\u2122"},{"appid":2,"success":15}]}}"#;
        let games = games(json, &[2, 1]);
        assert_eq!(games.len(), 1);
        assert_eq!(games[0].name, b"A");
        assert_eq!(games[0].rating, None);
    }

    #[test]
    fn addresses() {
        assert_eq!(
            address("h/", b"a/b.jpg?t=1"),
            Some(b"h/a/b.jpg?t=1".to_vec())
        );
        for wrong in ["", "/a", "a/../b", "a b", "a:b"] {
            assert_eq!(address("h/", wrong.as_bytes()), None);
        }
    }
}
