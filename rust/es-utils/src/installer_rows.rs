//! The pages that install themes, bezels, emulators and cores: what their rows say, their places, and what can be done.

use crate::case::lower;
use crate::path::file_name;
use crate::settings_page::{raw, tr, Label};
use crate::theme_page::Shown;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum State {
    Available,
    Installed,
    UpdateAvailable,
    /// By the distribution: ES leaves it alone
    System,
}

/// The icon at the left of a row. `is_pending` when something of it waits in the queue of the downloads.
pub fn sign(state: State, is_pending: bool, is_current: bool) -> &'static str {
    match state {
        _ if is_pending && is_current => "\u{F05E}",
        _ if is_pending => "\u{F04B}",
        State::Available => "\u{F019}",
        State::Installed => "\u{F058}",
        State::UpdateAvailable => "\u{F021}",
        State::System => "\u{F05A}",
    }
}

/// Whether the theme is the one that ES uses. The setting has the name of its folder.
pub fn is_current_theme(setting: &[u8], name: &[u8], address: &[u8]) -> bool {
    let setting = lower(setting);
    setting == lower(file_name(address)) || setting == lower(name)
}

/// What takes the pieces of a text, one after the other: some are translated.
pub type Out<'a> = &'a mut dyn FnMut(Shown);

fn say(out: Out, label: Label) {
    out(label.into());
}

fn put(out: Out, text: &[u8]) {
    out(Shown {
        text,
        is_translated: false,
    });
}

const PENDING: Label = tr("CURRENTLY IN DOWNLOAD QUEUE");
const LINE: Label = raw("\r\n");

pub struct Theme<'a> {
    pub author: &'a [u8],
    pub date: &'a [u8],
    pub address: &'a [u8],
    /// In megabytes, 0 when it is not known
    pub size: i32,
    pub stars: i32,
    pub is_current: bool,
    pub is_pending: bool,
}

pub fn theme_details(theme: &Theme, out: Out) {
    if theme.is_current {
        say(out, raw("\u{F05A}  "));
        say(out, tr("CURRENT THEME"));
        say(out, raw("  "));
    } else if theme.is_pending {
        return say(out, PENDING);
    }
    put(out, "\u{F007}  ".as_bytes());
    put(out, theme.author);
    if theme.size > 0 {
        put(out, format!("  \u{F019}  {}Mb", theme.size).as_bytes());
    }
    if !theme.date.is_empty() {
        say(out, raw("\r\n\u{F073}  "));
        put(out, theme.date);
        say(out, raw("  "));
        for _ in 0..theme.stars {
            say(out, raw("\u{F006} "));
        }
    }
    say(out, raw("\r\n\u{F0AC}  "));
    put(out, theme.address);
}

pub fn bezel_details(repository: &[u8], is_pending: bool, out: Out) {
    if is_pending {
        return say(out, PENDING);
    }
    say(out, raw("\u{F0AC}  "));
    put(out, repository);
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum BuildKind {
    /// Only a Flatpak would do, and this computer cannot use it
    None,
    AppImage,
    Archive,
    Flatpak,
}

pub struct Build<'a> {
    pub kind: BuildKind,
    /// Its identifier for a Flatpak
    pub version: &'a [u8],
    /// Empty when it is not known
    pub size: &'a [u8],
}

/// What would be installed.
pub fn build_text(build: &Build, out: Out) {
    let kind = match build.kind {
        BuildKind::None => return say(out, tr("Requires Flatpak")),
        BuildKind::AppImage => raw("AppImage"),
        BuildKind::Archive => tr("Archive"),
        BuildKind::Flatpak => raw("Flatpak"),
    };
    say(out, kind);
    say(out, raw("  "));
    put(out, build.version);
    if build.kind != BuildKind::Flatpak && !build.size.is_empty() {
        say(out, raw("  \u{F019}  "));
        put(out, build.size);
    }
}

pub struct Program<'a> {
    pub state: State,
    pub is_pending: bool,
    pub description: &'a [u8],
    /// None for a core, that only has a version
    pub build: Option<Build<'a>>,
    pub version: &'a [u8],
    /// With commas
    pub systems: &'a [u8],
}

/// An emulator, or a core.
pub fn program_details(program: &Program, out: Out) {
    if program.is_pending {
        return say(out, PENDING);
    }
    say(
        out,
        match program.state {
            State::Available => tr("NOT INSTALLED"),
            State::Installed => tr("INSTALLED"),
            State::UpdateAvailable => tr("UPDATE AVAILABLE"),
            State::System => tr("INSTALLED BY THE SYSTEM"),
        },
    );
    if let Some(build) = &program.build {
        if !program.description.is_empty() {
            say(out, raw("  "));
            put(out, program.description);
        }
        say(out, LINE);
        build_text(build, out);
    } else {
        say(out, raw("  \u{F073}  "));
        put(out, program.version);
    }
    if !program.systems.is_empty() {
        say(out, raw("\r\n\u{F11B}  "));
        put(out, program.systems);
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Choice {
    Install,
    Update,
    Remove,
}

/// What the window of a theme, of bezels or of a program offers. `is_used` for what cannot be removed.
pub fn choices(state: State, is_used: bool) -> &'static [Choice] {
    match state {
        State::Available => &[Choice::Install],
        State::Installed | State::UpdateAvailable if is_used => &[Choice::Update],
        State::UpdateAvailable => &[Choice::Update, Choice::Remove],
        State::Installed => &[Choice::Remove],
        State::System => &[],
    }
}

/// The bezels of a system once the ones of The Bezel Project are installed or removed. None if they stay.
pub fn bezels_after(current: &[u8], is_installed: bool) -> Option<&'static str> {
    const PROJECT: &str = "thebezelproject";
    if is_installed {
        let is_automatic = matches!(current, b"" | b"AUTO" | b"auto");
        is_automatic.then_some(PROJECT)
    } else {
        (current == PROJECT.as_bytes()).then_some("")
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    /// Its picture is 16:9
    Theme,
    /// Its logo is a square, and its place is there without one
    Program,
    /// The rows of The Bezel Project: an icon, a name, details and a narrow end
    Bezel,
}

/// The heights are the ones of the fonts then of the texts.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Sizes {
    pub window_width: f32,
    pub screen_height: f32,
    pub title_font: f32,
    pub details_font: f32,
}

/// The parts of the window that the columns take.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Columns {
    pub widths: [f32; 5],
    /// The largest picture, in pixels
    pub picture_width: f32,
    /// The width that the details really have, with some room
    pub details_width: f32,
}

fn least_height(sizes: &Sizes) -> f32 {
    let texts = (sizes.title_font + sizes.details_font * 3.0) * 1.15;
    texts.max(sizes.screen_height * 0.132)
}

pub fn columns(kind: Kind, sizes: &Sizes) -> Columns {
    let width = sizes.window_width;
    let square = least_height(sizes) / width;
    let icon = 42.0 / width;
    if kind == Kind::Bezel {
        let text = 1.0 - icon - 0.015 - 0.002;
        return Columns {
            widths: [icon, 0.015, text, 0.002, 0.0],
            picture_width: 0.0,
            details_width: 0.0,
        };
    }
    let (picture, space, part) = match kind {
        Kind::Theme => ((square * 1.7777).min(0.24), 0.002, 1.0),
        Kind::Program | Kind::Bezel => (square.min(0.24), 0.01, 0.85),
    };
    let text = 1.0 - icon - 0.015 - space - picture;
    Columns {
        widths: [icon, 0.015, text, space, picture],
        picture_width: width * picture * part,
        details_width: width * text * 0.9,
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Lines {
    pub height: f32,
    /// The space, the title, the details and the space, as parts of the height. 0 is what the others leave
    pub heights: [f32; 4],
    pub picture_height: f32,
}

/// Once the texts have their size.
pub fn lines(kind: Kind, sizes: &Sizes, title: f32, details: f32) -> Lines {
    if kind == Kind::Bezel {
        let height = title * 1.1 + details;
        return Lines {
            height,
            heights: [title / height, details / height, 0.0, 0.0],
            picture_height: 0.0,
        };
    }
    let texts = title + details;
    // long details make the row taller
    let height = least_height(sizes).max(texts + sizes.details_font * 0.5);
    let space = (height - texts) / height / 2.0;
    let (below, picture) = match kind {
        Kind::Theme => (0.0, 0.85),
        Kind::Program | Kind::Bezel => (space, 0.75),
    };
    Lines {
        height,
        heights: [space, title / height, details / height, below],
        picture_height: height * picture,
    }
}

/// Whether a theme is in the tab of the page: 0 all, 1 installed, 2 available. Any other tab shows the available ones,
/// as the comparison of the old page did.
pub fn theme_tab_shows(tab: u8, is_installed: bool) -> bool {
    tab == 0 || is_installed == (tab == 1)
}

/// The choice that opening a theme offers: an installed one can be updated, any other installed.
pub fn theme_open_state(is_installed: bool) -> State {
    if is_installed {
        State::UpdateAvailable
    } else {
        State::Available
    }
}

/// The title of a theme: the underscores of its name are spaces.
pub fn theme_title(name: &[u8]) -> Vec<u8> {
    name.iter()
        .map(|byte| if *byte == b'_' { b' ' } else { *byte })
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(write: impl Fn(Out)) -> String {
        let mut text = Vec::new();
        write(&mut |piece: Shown| {
            if piece.is_translated {
                text.push(b'_');
            }
            text.extend(piece.text);
        });
        String::from_utf8(text).unwrap()
    }

    fn theme() -> Theme<'static> {
        Theme {
            author: b"Ann",
            date: b"2026-01-02",
            address: b"https://a.b/c",
            size: 12,
            stars: 2,
            is_current: false,
            is_pending: false,
        }
    }

    #[test]
    fn a_theme_says_where_it_comes_from() {
        let all = "\u{F007}  Ann  \u{F019}  12Mb\r\n\u{F073}  2026-01-02  \u{F006} \u{F006} \r\n\u{F0AC}  https://a.b/c";
        assert_eq!(text(|out| theme_details(&theme(), out)), all);
        let current = Theme {
            is_current: true,
            is_pending: true,
            ..theme()
        };
        let expected = format!("\u{F05A}  _CURRENT THEME  {all}");
        assert_eq!(text(|out| theme_details(&current, out)), expected);
        let less = Theme {
            date: b"",
            size: 0,
            ..theme()
        };
        let expected = "\u{F007}  Ann\r\n\u{F0AC}  https://a.b/c";
        assert_eq!(text(|out| theme_details(&less, out)), expected);
    }

    #[test]
    fn the_folder_of_a_theme_has_the_name_of_its_repository() {
        let address = b"https://github.com/x/ES-Theme-Mono";
        assert!(is_current_theme(b"es-theme-mono", b"mono", address));
        assert!(is_current_theme(b"Mono", b"mono", address));
        assert!(!is_current_theme(b"other", b"mono", address));
    }

    #[test]
    fn a_program_says_what_would_be_installed() {
        let build = |kind| Build {
            kind,
            version: b"1.2",
            size: b"3 MB",
        };
        let program = |build, is_pending| Program {
            state: State::Available,
            is_pending,
            description: b"Fast",
            build,
            version: b"2026-01-02",
            systems: b"nes, snes",
        };
        let details = |program: Program| text(|out| program_details(&program, out));
        assert_eq!(
            details(program(Some(build(BuildKind::Archive)), false)),
            "_NOT INSTALLED  Fast\r\n_Archive  1.2  \u{F019}  3 MB\r\n\u{F11B}  nes, snes"
        );
        assert_eq!(
            details(program(None, false)),
            "_NOT INSTALLED  \u{F073}  2026-01-02\r\n\u{F11B}  nes, snes"
        );
        assert_eq!(details(program(None, true)), "_CURRENTLY IN DOWNLOAD QUEUE");
        let flatpak = text(|out| build_text(&build(BuildKind::Flatpak), out));
        assert_eq!(flatpak, "Flatpak  1.2");
        let none = text(|out| build_text(&build(BuildKind::None), out));
        assert_eq!(none, "_Requires Flatpak");
    }

    #[test]
    fn what_is_used_stays() {
        use Choice::{Install, Remove, Update};
        assert_eq!(choices(State::Available, false), [Install]);
        assert_eq!(choices(State::Installed, false), [Remove]);
        assert_eq!(choices(State::UpdateAvailable, false), [Update, Remove]);
        assert_eq!(choices(State::UpdateAvailable, true), [Update]);
        assert!(choices(State::System, false).is_empty());
    }

    #[test]
    fn the_bezels_that_the_player_chose_stay() {
        assert_eq!(bezels_after(b"auto", true), Some("thebezelproject"));
        assert_eq!(bezels_after(b"mine", true), None);
        assert_eq!(bezels_after(b"thebezelproject", false), Some(""));
        assert_eq!(bezels_after(b"mine", false), None);
    }

    #[test]
    fn long_details_make_the_row_taller() {
        let sizes = Sizes {
            window_width: 1000.0,
            screen_height: 1000.0,
            title_font: 30.0,
            details_font: 20.0,
        };
        let short = lines(Kind::Program, &sizes, 30.0, 40.0);
        assert!((short.height - 132.0).abs() < 0.01);
        assert!((short.heights.iter().sum::<f32>() - 1.0).abs() < 0.001);
        let long = lines(Kind::Program, &sizes, 30.0, 200.0);
        assert!((long.height - 240.0).abs() < 0.01);
        for kind in [Kind::Theme, Kind::Program] {
            let widths = columns(kind, &sizes).widths;
            assert!((widths.iter().sum::<f32>() - 1.0).abs() < 0.001);
        }
    }

    #[test]
    fn a_bezel_row_keeps_its_old_places() {
        let sizes = Sizes {
            window_width: 1000.0,
            screen_height: 1000.0,
            title_font: 30.0,
            details_font: 20.0,
        };
        let widths = columns(Kind::Bezel, &sizes).widths;
        assert!((widths[0] - 0.042).abs() < 0.0001);
        assert!((widths[1] - 0.015).abs() < 0.0001);
        assert!((widths[2] - 0.941).abs() < 0.0001);
        assert!((widths[3] - 0.002).abs() < 0.0001);
        assert_eq!(widths[4], 0.0);

        let row = lines(Kind::Bezel, &sizes, 30.0, 40.0);
        assert!((row.height - 73.0).abs() < 0.001);
        assert!((row.heights[0] - 30.0 / 73.0).abs() < 0.001);
        assert!((row.heights[1] - 40.0 / 73.0).abs() < 0.001);
        assert_eq!(
            (row.heights[2], row.heights[3], row.picture_height),
            (0.0, 0.0, 0.0)
        );
    }

    #[test]
    fn the_theme_tabs_filter_installed_and_available() {
        assert!(theme_tab_shows(0, true) && theme_tab_shows(0, false));
        assert!(theme_tab_shows(1, true) && !theme_tab_shows(1, false));
        assert!(!theme_tab_shows(2, true) && theme_tab_shows(2, false));
        assert!(!theme_tab_shows(9, true) && theme_tab_shows(9, false));
        assert_eq!(theme_open_state(true), State::UpdateAvailable);
        assert_eq!(theme_open_state(false), State::Available);
        assert_eq!(theme_title(b"es_theme_dark"), b"es theme dark");
    }
}
