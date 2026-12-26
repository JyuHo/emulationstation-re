//! What the views show about the selected game: its pictures, its badges, and the places of its texts.

use crate::metadata::Id;
use crate::path;

/// What a badge tells.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Fact {
    KidGame,
    GunGame,
    WheelGame,
    TrackballGame,
    SpinnerGame,
    Achievements,
    Netplay,
    Favorite,
    Hidden,
    Manual,
    Map,
    SaveStates,
}

/// A picture that is shown when a fact is true, or when it is not.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Badge {
    /// Its name in the themes
    pub name: &'static str,
    pub fact: Fact,
    pub when: bool,
}

const fn badge(name: &'static str, fact: Fact, when: bool) -> Badge {
    Badge { name, fact, when }
}

/// In the order in which they are drawn.
pub const BADGES: [Badge; 23] = [
    badge("md_kidgame", Fact::KidGame, true),
    badge("md_notkidgame", Fact::KidGame, false),
    badge("md_gungame", Fact::GunGame, true),
    badge("md_notgungame", Fact::GunGame, false),
    badge("md_wheelgame", Fact::WheelGame, true),
    badge("md_notwheelgame", Fact::WheelGame, false),
    badge("md_trackballgame", Fact::TrackballGame, true),
    badge("md_nottrackballgame", Fact::TrackballGame, false),
    badge("md_spinnergame", Fact::SpinnerGame, true),
    badge("md_notspinnergame", Fact::SpinnerGame, false),
    badge("md_cheevos", Fact::Achievements, true),
    badge("md_notcheevos", Fact::Achievements, false),
    badge("md_netplay", Fact::Netplay, true),
    badge("md_notnetplay", Fact::Netplay, false),
    badge("md_favorite", Fact::Favorite, true),
    badge("md_notfavorite", Fact::Favorite, false),
    badge("md_hidden", Fact::Hidden, true),
    badge("md_manual", Fact::Manual, true),
    badge("md_nomanual", Fact::Manual, false),
    badge("md_map", Fact::Map, true),
    badge("md_nomap", Fact::Map, false),
    badge("md_savestate", Fact::SaveStates, true),
    badge("md_nosavestate", Fact::SaveStates, false),
];

/// What is known of a fact. Without an answer, neither badge is shown.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Answer {
    None,
    No,
    Yes,
}

impl Badge {
    pub fn is_visible(&self, answer: Answer) -> bool {
        let wanted = if self.when { Answer::Yes } else { Answer::No };
        answer == wanted
    }
}

/// The achievements and the netplay: they need their setting, and a system that has them. A list of several systems has
/// games of all of them.
pub fn of_service(is_on: bool, is_supported: bool, has_several: bool, has: bool) -> Answer {
    if !is_on || !(is_supported || has_several) {
        Answer::None
    } else if has {
        Answer::Yes
    } else {
        Answer::No
    }
}

/// The pictures that a theme can show, and those of the game to try for each one.
pub const PICTURES: [(&str, &[Id]); 18] = [
    ("md_marquee", &[Id::Marquee, Id::Wheel]),
    ("md_fanart", &[Id::FanArt, Id::TitleShot, Id::Image]),
    ("md_titleshot", &[Id::TitleShot, Id::Image]),
    ("md_boxart", &[Id::BoxArt, Id::Thumbnail]),
    ("md_wheel", &[Id::Wheel, Id::Marquee]),
    ("md_cartridge", &[Id::Cartridge]),
    ("md_boxback", &[Id::BoxBack]),
    ("md_mix", &[Id::Mix, Id::Image, Id::Thumbnail]),
    // Nothing takes the place of these ones
    ("md_image_only", &[Id::Image]),
    ("md_thumbnail_only", &[Id::Thumbnail]),
    ("md_marquee_only", &[Id::Marquee]),
    ("md_wheel_only", &[Id::Wheel]),
    ("md_fanart_only", &[Id::FanArt]),
    ("md_titleshot_only", &[Id::TitleShot]),
    ("md_boxart_only", &[Id::BoxArt]),
    ("md_boxback_only", &[Id::BoxBack]),
    ("md_cartridge_only", &[Id::Cartridge]),
    ("md_mix_only", &[Id::Mix]),
];

/// The main picture of a view.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum MainPicture {
    Image,
    Thumbnail,
    ImageOrThumbnail,
}

pub fn main_picture(is_video_view: bool, shows_thumbnail: bool) -> MainPicture {
    match (is_video_view, shows_thumbnail) {
        (true, true) => MainPicture::Image,
        (true, false) => MainPicture::Thumbnail,
        (false, _) => MainPicture::ImageOrThumbnail,
    }
}

/// The first games of a folder, for its description.
pub fn folder_games<'a>(names: impl Iterator<Item = &'a [u8]>) -> Vec<u8> {
    const SHOWN: usize = 6;
    let mut text = b"\n".to_vec();
    for (place, name) in names.take(SHOWN).enumerate() {
        if place > 0 {
            text.push(b'\n');
        }
        text.extend_from_slice(b"- ");
        text.extend_from_slice(name);
    }
    text
}

/// Where the part of the theme for one game can be: by the name of the game, then by its CRC.
pub fn extras_files(folder: &[u8], stem: &[u8], crc: &[u8]) -> Vec<Vec<u8>> {
    let mut files = Vec::new();
    if folder.ends_with(b".xml") {
        files.push(folder.to_vec());
    }
    // a game does not always have a CRC
    let names = [Some(stem), Some(crc).filter(|crc| !crc.is_empty())];
    for end in [&b".xml"[..], b"/theme.xml"] {
        for name in names.into_iter().flatten() {
            files.push(path::combine(folder, &[name, end].concat()));
        }
    }
    files
}

const COLUMNS: usize = 2;
const MARGIN: f32 = 0.01;

fn column_width(screen: [f32; 2]) -> f32 {
    (screen[0] * 0.48) / COLUMNS as f32
}

/// The places of the names of the texts, in two columns. `heights` are theirs.
pub fn label_places(screen: [f32; 2], heights: &[f32]) -> Vec<[f32; 2]> {
    let rows = (heights.len() / COLUMNS).max(1);
    let mut places: Vec<[f32; 2]> = Vec::with_capacity(heights.len());
    for index in 0..heights.len() {
        let place = match places.last() {
            Some(above) if index % rows != 0 => [
                above[0],
                above[1] + (heights[index - 1] + MARGIN * screen[1]),
            ],
            _ => [
                screen[0] * MARGIN + column_width(screen) * (index / rows) as f32,
                screen[1] * 0.625,
            ],
        };
        places.push(place);
    }
    places
}

/// The width that a value has at the right of its name.
pub fn value_width(screen: [f32; 2], label_width: f32) -> f32 {
    column_width(screen) - label_width
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn badges_need_an_answer() {
        let [kid, not_kid, ..] = BADGES;
        assert!(kid.is_visible(Answer::Yes) && !kid.is_visible(Answer::No));
        assert!(!not_kid.is_visible(Answer::Yes) && not_kid.is_visible(Answer::No));
        assert!(BADGES.iter().all(|badge| !badge.is_visible(Answer::None)));
    }

    #[test]
    fn services_need_their_setting_and_their_system() {
        assert_eq!(of_service(false, true, true, true), Answer::None);
        assert_eq!(of_service(true, false, false, true), Answer::None);
        assert_eq!(of_service(true, false, true, true), Answer::Yes);
        assert_eq!(of_service(true, true, false, false), Answer::No);
    }

    #[test]
    fn a_folder_names_its_first_games() {
        let names = ["a", "b", "c", "d", "e", "f", "g"].map(str::as_bytes);
        assert_eq!(
            folder_games(names.into_iter()),
            b"\n- a\n- b\n- c\n- d\n- e\n- f"
        );
        assert_eq!(folder_games(std::iter::empty()), b"\n");
    }

    #[test]
    fn extras_are_looked_for_by_name_then_by_crc() {
        let files = extras_files(b"/x", b"game", b"12AB");
        let texts: Vec<_> = files.iter().map(|file| file.as_slice()).collect();
        let wanted = [
            "/x/game.xml",
            "/x/12AB.xml",
            "/x/game/theme.xml",
            "/x/12AB/theme.xml",
        ];
        assert_eq!(texts, wanted.map(str::as_bytes));
        assert_eq!(extras_files(b"/x", b"game", b"").len(), 2);
        assert_eq!(extras_files(b"/x.xml", b"game", b"")[0], b"/x.xml");
    }

    #[test]
    fn labels_are_in_two_columns() {
        let places = label_places([1000.0, 1000.0], &[20.0; 4]);
        assert_eq!(places[0], [10.0, 625.0]);
        assert_eq!(places[1], [10.0, 655.0]);
        assert_eq!(places[2], [250.0, 625.0]);
        assert_eq!(value_width([1000.0, 1000.0], 40.0), 200.0);
    }
}
