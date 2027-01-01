//! What the views show about the selected game: its pictures, its badges, and the places of its texts.

use crate::metadata::Id;
use crate::path;
use crate::ui_texts::{self, Plural, Texts, Value};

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

/// The description of a folder: how many games it contains, and the first ones.
pub fn folder_description(names: &[&[u8]], texts: &mut impl Texts) -> Vec<u8> {
    let list = folder_games(names.iter().copied());
    let count = names.len() as i32;
    let template = texts.plural(Plural::FolderGames, count);
    ui_texts::format_limited(&template, &[Value::Int(count), Value::Text(&list)], 2048)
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

/// What the details of a folder have.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct FolderPictureFlags {
    pub has_video: bool,
    pub video_shows_snapshots: bool,
    pub has_thumbs: bool,
    pub is_video_view: bool,
    pub has_thumbnail: bool,
    pub thumbnail_has_image: bool,
}

/// What the folder does with its pictures. The main image checks whether the picture it set was loaded itself.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct FolderPicturePlan {
    pub uses_video: bool,
    pub video_grid: bool,
    pub video_before_picture: bool,
    pub set_thumbnail: bool,
    pub set_image_main: bool,
}

pub fn folder_pictures(flags: &FolderPictureFlags) -> FolderPicturePlan {
    let uses_video = flags.has_video && flags.video_shows_snapshots;
    let is_beside_thumbnail = flags.is_video_view && flags.has_thumbnail;
    FolderPicturePlan {
        uses_video,
        video_grid: uses_video && flags.has_thumbs,
        video_before_picture: uses_video && !flags.has_thumbs,
        set_thumbnail: flags.has_thumbnail && !flags.thumbnail_has_image,
        set_image_main: uses_video || is_beside_thumbnail,
    }
}

/// The columns and the rows of the grid of the pictures of a folder.
pub const FOLDER_GRID: [i32; 2] = [3, 2];

/// The cells of the pictures of a folder, in the order in which they are added: the columns first.
pub fn folder_grid_cells(count: usize) -> Vec<[i32; 2]> {
    let mut cells = Vec::new();
    let mut index = 0;
    for x in 0..FOLDER_GRID[0] {
        for y in 0..FOLDER_GRID[1] {
            if index >= count {
                break;
            }
            cells.push([x, y]);
            index += 1;
        }
    }
    cells
}

/// The size of one cell of the grid of the pictures of a folder.
pub fn folder_grid_cell_size(target: [f32; 2]) -> [f32; 2] {
    [
        target[0] / FOLDER_GRID[0] as f32,
        target[1] / FOLDER_GRID[1] as f32,
    ]
}

/// A metadata text, or the unknown word when it is empty.
pub fn value_or_unknown<'a>(value: &'a [u8], unknown: &'a [u8]) -> &'a [u8] {
    if value.is_empty() {
        unknown
    } else {
        value
    }
}

/// The word that tells whether a game is a favorite.
pub fn favorite_text<'a>(favorite: bool, yes: &'a [u8], no: &'a [u8]) -> &'a [u8] {
    if favorite {
        yes
    } else {
        no
    }
}

/// How many can play: in one digit when the theme asks for it, or unknown when it is empty.
pub fn players_text(value: &[u8], single_digit: bool, unknown: &[u8]) -> Vec<u8> {
    if single_digit {
        crate::game_views::most_players(value).to_vec()
    } else {
        value_or_unknown(value, unknown).to_vec()
    }
}

/// Whether a metadata that can hold a file has one. With the preloaded medias, a non-empty path is enough.
pub trait MediaProbe {
    fn is_preloaded(&self) -> bool;
    fn path_non_empty(&self) -> bool;
    fn exists(&self) -> bool;
}

pub fn media_exists(probe: &impl MediaProbe) -> bool {
    if probe.is_preloaded() {
        probe.path_non_empty()
    } else {
        probe.exists()
    }
}

/// What is known of the saved states of a game.
pub trait SaveStateFactProbe {
    fn is_enabled(&self) -> bool;
    fn has_saves(&self) -> bool;
}

pub fn save_states_answer(probe: &impl SaveStateFactProbe) -> Answer {
    if !probe.is_enabled() {
        Answer::None
    } else if probe.has_saves() {
        Answer::Yes
    } else {
        Answer::No
    }
}

/// Whether a list has the games of several systems.
pub fn has_several_systems(is_collection: bool, is_game_system: bool) -> bool {
    is_collection || !is_game_system
}

/// The media that fills the screen when a game starts.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum LaunchMedia {
    None,
    Video,
    Image,
    Thumbnail,
}

/// The media shown first: the video, then the main image, then its thumbnail. The extras of the theme come after.
pub fn launch_media(video: bool, image: bool, thumbnail: bool) -> LaunchMedia {
    if video {
        LaunchMedia::Video
    } else if image {
        LaunchMedia::Image
    } else if thumbnail {
        LaunchMedia::Thumbnail
    } else {
        LaunchMedia::None
    }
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

    struct FolderTexts {
        plural: Option<(Plural, i32)>,
        long: bool,
    }

    impl Texts for FolderTexts {
        fn translate(&mut self, text: &[u8], _is_translated: bool) -> Vec<u8> {
            text.to_vec()
        }

        fn plural(&mut self, plural: Plural, count: i32) -> Vec<u8> {
            self.plural = Some((plural, count));
            if self.long {
                let mut template = b"%i games: ".to_vec();
                template.extend_from_slice(&vec![b'x'; 2100]);
                return template;
            }
            b"%i jeu(x), dont : %s".to_vec()
        }

        fn joystick(&mut self, text: &[u8]) -> Vec<u8> {
            text.to_vec()
        }
    }

    #[test]
    fn a_folder_describes_its_games() {
        let mut texts = FolderTexts {
            plural: None,
            long: false,
        };
        let names = [b"a".as_slice(), b"b", b"c"];
        assert_eq!(
            folder_description(&names, &mut texts),
            b"3 jeu(x), dont : \n- a\n- b\n- c"
        );
        assert_eq!(texts.plural, Some((Plural::FolderGames, 3)));
        assert_eq!(folder_description(&[], &mut texts), b"0 jeu(x), dont : \n");
        assert_eq!(texts.plural, Some((Plural::FolderGames, 0)));
        let names = [b"a\0b".as_slice(), b"\xff"];
        assert_eq!(
            folder_description(&names, &mut texts),
            b"2 jeu(x), dont : \n- a"
        );
        let mut long = FolderTexts {
            plural: None,
            long: true,
        };
        assert_eq!(folder_description(&names, &mut long).len(), 2047);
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

    #[test]
    fn pictures_of_a_folder() {
        let flags = |change: &dyn Fn(&mut FolderPictureFlags)| {
            let mut flags = FolderPictureFlags {
                has_video: true,
                video_shows_snapshots: true,
                has_thumbs: true,
                is_video_view: false,
                has_thumbnail: true,
                thumbnail_has_image: false,
            };
            change(&mut flags);
            folder_pictures(&flags)
        };
        let video = flags(&|_| {});
        assert_eq!(
            video,
            FolderPicturePlan {
                uses_video: true,
                video_grid: true,
                video_before_picture: false,
                set_thumbnail: true,
                set_image_main: true,
            }
        );
        let no_thumbs = flags(&|f| f.has_thumbs = false);
        assert!(no_thumbs.video_before_picture && !no_thumbs.video_grid);
        let no_video = flags(&|f| f.has_video = false);
        assert_eq!(
            no_video,
            FolderPicturePlan {
                uses_video: false,
                video_grid: false,
                video_before_picture: false,
                set_thumbnail: true,
                set_image_main: false,
            }
        );
        let video_view = flags(&|f| {
            f.has_video = false;
            f.video_shows_snapshots = false;
            f.is_video_view = true;
        });
        assert!(video_view.set_image_main);
        let no_thumbnail_component = flags(&|f| {
            f.has_video = false;
            f.is_video_view = true;
            f.has_thumbnail = false;
        });
        assert!(!no_thumbnail_component.set_thumbnail);
        assert!(!no_thumbnail_component.set_image_main);
        let thumbnail_there = flags(&|f| f.thumbnail_has_image = true);
        assert!(!thumbnail_there.set_thumbnail);

        assert_eq!(
            folder_grid_cells(8),
            [[0, 0], [0, 1], [1, 0], [1, 1], [2, 0], [2, 1]]
        );
        assert_eq!(folder_grid_cells(3), [[0, 0], [0, 1], [1, 0]]);
        assert!(folder_grid_cells(0).is_empty());
        assert_eq!(folder_grid_cell_size([300.0, 200.0]), [100.0, 100.0]);
    }

    #[test]
    fn launch_media_priority() {
        assert_eq!(launch_media(true, true, true), LaunchMedia::Video);
        assert_eq!(launch_media(false, true, true), LaunchMedia::Image);
        assert_eq!(launch_media(false, false, true), LaunchMedia::Thumbnail);
        assert_eq!(launch_media(false, false, false), LaunchMedia::None);
    }

    struct Media {
        preload: bool,
        non_empty: bool,
        exists: bool,
        calls: std::cell::RefCell<Vec<&'static str>>,
    }

    impl MediaProbe for Media {
        fn is_preloaded(&self) -> bool {
            self.calls.borrow_mut().push("preload");
            self.preload
        }
        fn path_non_empty(&self) -> bool {
            self.calls.borrow_mut().push("path");
            self.non_empty
        }
        fn exists(&self) -> bool {
            self.calls.borrow_mut().push("exists");
            self.exists
        }
    }

    #[test]
    fn media_facts_follow_the_preload_setting() {
        let media = |preload, non_empty, exists| {
            let probe = Media {
                preload,
                non_empty,
                exists,
                calls: std::cell::RefCell::new(Vec::new()),
            };
            let found = media_exists(&probe);
            (found, probe.calls.into_inner())
        };
        assert_eq!(media(true, true, false), (true, vec!["preload", "path"]));
        assert_eq!(media(true, false, true), (false, vec!["preload", "path"]));
        assert_eq!(media(false, false, true), (true, vec!["preload", "exists"]));
        assert_eq!(
            media(false, true, false),
            (false, vec!["preload", "exists"])
        );
    }

    struct Saves {
        enabled: bool,
        has: bool,
        calls: std::cell::RefCell<Vec<&'static str>>,
    }

    impl SaveStateFactProbe for Saves {
        fn is_enabled(&self) -> bool {
            self.calls.borrow_mut().push("enabled");
            self.enabled
        }
        fn has_saves(&self) -> bool {
            self.calls.borrow_mut().push("saves");
            self.has
        }
    }

    #[test]
    fn saved_states_facts() {
        let answer = |enabled, has| {
            let probe = Saves {
                enabled,
                has,
                calls: std::cell::RefCell::new(Vec::new()),
            };
            let answer = save_states_answer(&probe);
            (answer, probe.calls.into_inner())
        };
        assert_eq!(answer(false, true), (Answer::None, vec!["enabled"]));
        assert_eq!(answer(true, true), (Answer::Yes, vec!["enabled", "saves"]));
        assert_eq!(answer(true, false), (Answer::No, vec!["enabled", "saves"]));
    }

    #[test]
    fn lists_of_several_systems() {
        assert!(has_several_systems(true, true));
        assert!(has_several_systems(false, false));
        assert!(!has_several_systems(false, true));
    }

    #[test]
    fn texts_of_the_details() {
        assert_eq!(value_or_unknown(b"", b"Unknown"), b"Unknown");
        assert_eq!(value_or_unknown(b"Capcom", b"Unknown"), b"Capcom");
        assert_eq!(favorite_text(true, b"YES", b"NO"), b"YES");
        assert_eq!(favorite_text(false, b"YES", b"NO"), b"NO");
        assert_eq!(players_text(b"1-4", true, b"Unknown"), b"4");
        assert_eq!(players_text(b"", true, b"Unknown"), b"1");
        assert_eq!(players_text(b"1-4", false, b"Unknown"), b"1-4");
        assert_eq!(players_text(b"", false, b"Unknown"), b"Unknown");
    }
}
