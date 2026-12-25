//! The views of the lists of games: which one a system has, how they follow each other, and the pictures they show.

use crate::metadata::Id;
use crate::numbers::to_integer;

/// A view of the theme.
#[derive(Clone, Copy)]
pub struct View<'a> {
    pub name: &'a [u8],
    /// The one that it is made from. Empty for a view of ES.
    pub base: &'a [u8],
}

/// `ViewController::GameListViewType` has the same numbers.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Basic = 1,
    Detailed,
    Grid,
    Video,
    Carousel,
}

pub struct Wanted<'a> {
    /// The choice of the user for all the systems.
    pub everywhere: &'a [u8],
    /// The one for this system.
    pub here: &'a [u8],
    /// The one of the theme.
    pub default: &'a [u8],
}

#[derive(Debug, PartialEq)]
pub struct Choice<'a> {
    pub kind: Kind,
    /// The name of the view, if the theme made it.
    pub name: &'a [u8],
    /// Whether the size of the grid that the user chose for all the systems is used.
    pub has_common_grid: bool,
    /// The games tell the view: one with a video, then one with a thumbnail. `kind` is for those that have neither.
    pub looks_for_videos: bool,
    pub looks_for_thumbnails: bool,
}

pub fn choose<'a>(views: &[View<'a>], wanted: &Wanted<'a>) -> Choice<'a> {
    let has = |name: &[u8]| !name.is_empty() && views.iter().any(|view| view.name == name);
    let everywhere = Some(wanted.everywhere).filter(|name| has(name) && *name != b"automatic");
    let here = Some(wanted.here).filter(|name| has(name));
    let default = Some(wanted.default).filter(|name| has(name));

    let chosen = here.or(everywhere).or(default).unwrap_or_default();
    let base = views
        .iter()
        .find(|view| view.name == chosen)
        .map_or(&b""[..], |view| view.base);
    let (name, chosen) = if base.is_empty() {
        (&b""[..], chosen)
    } else {
        (chosen, base)
    };

    let kind = match chosen {
        b"basic" => Some(Kind::Basic),
        b"detailed" => Some(Kind::Detailed),
        b"grid" if has(b"grid") => Some(Kind::Grid),
        b"video" if has(b"video") => Some(Kind::Video),
        b"gamecarousel" if has(b"gamecarousel") => Some(Kind::Carousel),
        _ => None,
    };
    // The user has the detailed view, but the theme prefers another one: it is not used if there is nothing to show
    let can_be_basic =
        kind == Some(Kind::Detailed) && default.is_some_and(|name| name != b"detailed");
    let depends = here.is_none() && (kind.is_none() || can_be_basic);
    let looks = depends && wanted.default != b"basic";
    Choice {
        kind: kind.filter(|_| !depends).unwrap_or(Kind::Basic),
        name,
        has_common_grid: everywhere.is_none() || here.is_none() || here == everywhere,
        looks_for_videos: looks && !can_be_basic && has(b"video"),
        looks_for_thumbnails: looks,
    }
}

/// How a view replaces another one.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Transition {
    Instant,
    Fade,
    Slide,
}

/// The one that the user chose, or the one of the theme.
pub fn transition(chosen: &[u8], of_theme: &[u8], is_instant: bool) -> Transition {
    let is_known = |name: &[u8]| !name.is_empty() && name != b"auto";
    let name = if !is_known(chosen) && is_known(of_theme) {
        of_theme
    } else {
        chosen
    };
    match name {
        _ if is_instant => Transition::Instant,
        b"fade" => Transition::Fade,
        b"slide" | b"auto" | b"fade & slide" => Transition::Slide,
        _ => Transition::Instant,
    }
}

/// By how many places the lists turn, so that this one is in the middle and has neighbors on both sides.
pub fn turn(current: i32, count: i32) -> i32 {
    if count > 2 {
        count / 2 - current
    } else {
        0
    }
}

/// Where the views find the picture of a game. The numbers are those of `ImageSource`.
const SOURCES: [Option<Id>; 10] = [
    Some(Id::Thumbnail),
    Some(Id::Image),
    Some(Id::Marquee),
    Some(Id::Marquee), // or its name
    Some(Id::FanArt),
    Some(Id::TitleShot),
    Some(Id::BoxArt),
    Some(Id::Cartridge),
    None, // the back of the box: nothing reads it
    Some(Id::Mix),
];

/// The pictures to try for the tile of a game, the first one that it has is shown.
pub fn tile_pictures(source: usize) -> Vec<Id> {
    match SOURCES.get(source).copied().flatten() {
        Some(Id::Image) => vec![Id::Image],
        Some(Id::TitleShot) => vec![Id::TitleShot, Id::Image, Id::Thumbnail],
        Some(Id::Thumbnail) | None => vec![Id::Thumbnail],
        Some(id) => vec![id, Id::Thumbnail],
    }
}

/// The same for the picture shown before a video.
pub fn video_pictures(source: usize) -> Vec<Id> {
    const MARQUEE_OR_TEXT: usize = 3;
    match SOURCES.get(source).copied().flatten() {
        Some(Id::Thumbnail) => vec![Id::Thumbnail, Id::Image],
        Some(Id::BoxArt) => vec![Id::BoxArt, Id::Thumbnail, Id::Image],
        Some(id) if id != Id::Image && source != MARQUEE_OR_TEXT => {
            vec![id, Id::Image, Id::Thumbnail]
        }
        _ => vec![Id::Image, Id::Thumbnail],
    }
}

/// How many can play, in one digit for the pictures of the themes: "4" for "1-4", or for "4+".
pub fn most_players(value: &[u8]) -> &[u8] {
    if let Some(end) = value.iter().rposition(|byte| *byte == b'+') {
        return &value[..end];
    }
    if let Some(dash) = value.iter().rposition(|byte| *byte == b'-') {
        return &value[dash + 1..];
    }
    match to_integer(value) {
        10.. => b"9",
        0 => b"1",
        _ => value,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const VIEWS: [View; 4] = [
        View {
            name: b"detailed",
            base: b"",
        },
        View {
            name: b"video",
            base: b"",
        },
        View {
            name: b"grid",
            base: b"",
        },
        View {
            name: b"Wall",
            base: b"grid",
        },
    ];

    fn chosen<'a>(everywhere: &'a str, here: &'a str, default: &'a str) -> Choice<'a> {
        let [everywhere, here, default] = [everywhere, here, default].map(str::as_bytes);
        choose(
            &VIEWS,
            &Wanted {
                everywhere,
                here,
                default,
            },
        )
    }

    #[test]
    fn views() {
        let wall = chosen("Wall", "", "video");
        assert_eq!(
            (wall.kind, wall.name, wall.has_common_grid),
            (Kind::Grid, &b"Wall"[..], true)
        );
        let here = chosen("Wall", "grid", "video");
        assert_eq!(
            (here.kind, here.name, here.has_common_grid),
            (Kind::Grid, &b""[..], false)
        );
        assert_eq!(
            (
                chosen("gone", "gone", "video").kind,
                chosen("automatic", "", "Wall").kind
            ),
            (Kind::Video, Kind::Grid)
        );

        let looks = |choice: Choice| {
            (
                choice.kind,
                choice.looks_for_videos,
                choice.looks_for_thumbnails,
            )
        };
        assert_eq!(
            looks(chosen("automatic", "", "")),
            (Kind::Basic, true, true)
        );
        assert_eq!(
            looks(chosen("automatic", "", "basic")),
            (Kind::Basic, false, false)
        );
        assert_eq!(
            looks(chosen("detailed", "", "grid")),
            (Kind::Basic, false, true)
        );
        assert_eq!(
            looks(chosen("detailed", "", "detailed")),
            (Kind::Detailed, false, false)
        );
        assert_eq!(
            looks(chosen("", "detailed", "grid")),
            (Kind::Detailed, false, false)
        );
    }

    #[test]
    fn transitions() {
        let of = |chosen: &str, theme: &str| transition(chosen.as_bytes(), theme.as_bytes(), false);
        assert_eq!(
            (of("auto", "fade"), of("slide", "fade"), of("", "auto")),
            (Transition::Fade, Transition::Slide, Transition::Instant)
        );
        assert_eq!(
            (
                of("auto", ""),
                of("fade & slide", ""),
                of("instant", "fade")
            ),
            (Transition::Slide, Transition::Slide, Transition::Instant)
        );
        assert_eq!(transition(b"fade", b"", true), Transition::Instant);
        assert_eq!((turn(0, 5), turn(4, 5), turn(1, 2)), (2, -2, 0));
    }

    #[test]
    fn pictures() {
        assert_eq!(
            (tile_pictures(1), tile_pictures(8), tile_pictures(3)),
            (
                vec![Id::Image],
                vec![Id::Thumbnail],
                vec![Id::Marquee, Id::Thumbnail]
            )
        );
        assert_eq!(video_pictures(2), [Id::Marquee, Id::Image, Id::Thumbnail]);
        assert_eq!(
            (video_pictures(3), video_pictures(99)),
            (
                vec![Id::Image, Id::Thumbnail],
                vec![Id::Image, Id::Thumbnail]
            )
        );
        let players = ["1-4", "4+", "12", "", "2"].map(|value| most_players(value.as_bytes()));
        assert_eq!(players, [&b"4"[..], b"4", b"9", b"1", b"2"]);
    }
}
