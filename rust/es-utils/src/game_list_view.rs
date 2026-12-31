//! The rules of the lists of games: what the cursor opens, the quick buttons of a view, where a folder's pictures
//! are, and the medias that a theme opens.

use crate::list_actions::Action;
use crate::numbers::to_integer;
use crate::path;

/// What the selected entry is.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum EntryKind {
    Game,
    Folder,
    Placeholder,
    Other,
}

/// What launching the selected entry does.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SelectedAction {
    None,
    Back,
    Launch,
    Folder,
}

/// The action of launching the selected entry. `is_parent`: its path is `..`.
pub fn selected_action(has_stack: bool, kind: EntryKind, is_parent: bool) -> SelectedAction {
    let is_folder = kind == EntryKind::Folder;
    if has_stack && (kind == EntryKind::Placeholder || is_folder) && is_parent {
        SelectedAction::Back
    } else if kind == EntryKind::Game {
        SelectedAction::Launch
    } else if is_folder {
        SelectedAction::Folder
    } else {
        SelectedAction::None
    }
}

/// The kind of a list of games, for its quick buttons.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ListKind {
    Basic,
    Detailed,
    Grid,
    Carousel,
}

/// A button that changes the system from a list of games.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Button {
    Left,
    Right,
    L2,
    R2,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct QuickButtons {
    pub right: Button,
    pub left: Button,
}

/// The buttons that change the system from a list: left and right, or the shoulders for the grid and a horizontal
/// carousel.
pub fn quick_buttons(kind: ListKind, horizontal_carousel: bool) -> QuickButtons {
    match kind {
        ListKind::Grid => QuickButtons {
            right: Button::R2,
            left: Button::L2,
        },
        ListKind::Carousel if horizontal_carousel => QuickButtons {
            right: Button::R2,
            left: Button::L2,
        },
        _ => QuickButtons {
            right: Button::Right,
            left: Button::Left,
        },
    }
}

/// Whether the first game has to be selected after the parent folder `..` is put in the list.
pub fn starts_on_parent(
    show_parent_folder: bool,
    has_stack: bool,
    count: usize,
    cursor: usize,
) -> bool {
    show_parent_folder && has_stack && count > 1 && cursor == 0
}

/// The picture of the parent folder of a group in a grid. `theme_logo` is the path of the logo of the parent theme,
/// if it has one.
pub fn parent_folder_image<'a>(
    stack_size: usize,
    is_group_child: bool,
    theme_logo: &'a [u8],
    start_path: &[u8],
    children: &[(&'a [u8], &'a [u8])],
) -> &'a [u8] {
    if stack_size != 1 || !is_group_child {
        return &[];
    }
    if !theme_logo.is_empty() {
        return theme_logo;
    }
    children
        .iter()
        .find(|(path, _)| *path == start_path)
        .map_or(&[][..], |(_, image)| *image)
}

/// What opening an action of a game does.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum MediaTarget {
    None,
    AllMedias,
    Achievements,
    Video,
    Manual,
    Map,
}

pub fn media_target(action: Action) -> MediaTarget {
    match action {
        Action::Medias => MediaTarget::AllMedias,
        Action::Achievements => MediaTarget::Achievements,
        Action::Video => MediaTarget::Video,
        Action::Manual => MediaTarget::Manual,
        Action::Map => MediaTarget::Map,
        _ => MediaTarget::None,
    }
}

/// The identifier of the retro achievements of a game, or 0 when it has none.
pub fn cheevo_id(value: &[u8]) -> i32 {
    to_integer(value)
}

/// Whether a media is a PDF, from its path.
pub fn is_pdf(path: &[u8]) -> bool {
    path::extension(path, true).eq_ignore_ascii_case(b".pdf")
}

/// Whether the path binding of an extra shows the media of a game.
pub fn binding_is_game_media(binding: &[u8]) -> bool {
    binding
        .windows(b"{game:".len())
        .any(|part| part == b"{game:")
}

/// Whether a path binding has the media of a game.
pub fn shows_game_media(binding: &[u8], has_media: bool) -> bool {
    binding_is_game_media(binding) && has_media
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn opening_the_cursor() {
        assert_eq!(
            selected_action(true, EntryKind::Placeholder, true),
            SelectedAction::Back
        );
        assert_eq!(
            selected_action(true, EntryKind::Folder, true),
            SelectedAction::Back
        );
        assert_eq!(
            selected_action(false, EntryKind::Placeholder, true),
            SelectedAction::None
        );
        assert_eq!(
            selected_action(true, EntryKind::Folder, false),
            SelectedAction::Folder
        );
        assert_eq!(
            selected_action(true, EntryKind::Game, false),
            SelectedAction::Launch
        );
        assert_eq!(
            selected_action(true, EntryKind::Game, true),
            SelectedAction::Launch
        );
        assert_eq!(
            selected_action(true, EntryKind::Other, false),
            SelectedAction::None
        );
    }

    #[test]
    fn quick_buttons_follow_the_view() {
        let left_right = QuickButtons {
            right: Button::Right,
            left: Button::Left,
        };
        let shoulders = QuickButtons {
            right: Button::R2,
            left: Button::L2,
        };
        assert_eq!(quick_buttons(ListKind::Basic, true), left_right);
        assert_eq!(quick_buttons(ListKind::Detailed, false), left_right);
        assert_eq!(quick_buttons(ListKind::Grid, false), shoulders);
        assert_eq!(quick_buttons(ListKind::Carousel, true), shoulders);
        assert_eq!(quick_buttons(ListKind::Carousel, false), left_right);
    }

    #[test]
    fn parent_folder_selection_and_image() {
        assert!(starts_on_parent(true, true, 2, 0));
        assert!(!starts_on_parent(false, true, 2, 0));
        assert!(!starts_on_parent(true, false, 2, 0));
        assert!(!starts_on_parent(true, true, 1, 0));
        assert!(!starts_on_parent(true, true, 2, 1));

        let children = [
            (&b"/roms/gba"[..], &b"logo.png"[..]),
            (&b"/roms/snes"[..], &b"snes.png"[..]),
        ];
        assert_eq!(
            parent_folder_image(1, true, b"", b"/roms/snes", &children),
            b"snes.png"
        );
        assert_eq!(
            parent_folder_image(1, true, b"theme.png", b"/roms/snes", &children),
            b"theme.png"
        );
        assert_eq!(
            parent_folder_image(2, true, b"theme.png", b"/roms/snes", &children),
            b""
        );
        assert_eq!(
            parent_folder_image(1, false, b"theme.png", b"/roms/snes", &children),
            b""
        );
        assert_eq!(
            parent_folder_image(1, true, b"", b"/roms/nes", &children),
            b""
        );
    }

    #[test]
    fn medias_of_games() {
        assert_eq!(media_target(Action::Medias), MediaTarget::AllMedias);
        assert_eq!(media_target(Action::Video), MediaTarget::Video);
        assert_eq!(media_target(Action::Manual), MediaTarget::Manual);
        assert_eq!(media_target(Action::Map), MediaTarget::Map);
        assert_eq!(
            media_target(Action::Achievements),
            MediaTarget::Achievements
        );
        assert_eq!(media_target(Action::Launch), MediaTarget::None);
        assert_eq!(media_target(Action::None), MediaTarget::None);

        assert_eq!(cheevo_id(b"123"), 123);
        assert_eq!(cheevo_id(b""), 0);
        assert_eq!(cheevo_id(b"abc"), 0);
        assert_eq!(cheevo_id(b" 4 x"), 4);

        assert!(is_pdf(b"/docs/manual.PDF"));
        assert!(is_pdf(b"manual.pdf"));
        assert!(!is_pdf(b"/docs/manual.pdf.txt"));
        assert!(!is_pdf(b"/docs/manual"));
        assert_eq!(path::extension(b"a.b.pdf", true), b".pdf");

        assert!(binding_is_game_media(b"images/{game:image}"));
        assert!(!binding_is_game_media(b"images/{system:logo}"));
        assert!(shows_game_media(b"{game:image}", true));
        assert!(!shows_game_media(b"{game:image}", false));
        assert!(!shows_game_media(b"plain.png", true));
    }
}
