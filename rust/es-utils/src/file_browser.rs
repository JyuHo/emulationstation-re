//! The window that lets the user choose a file or a folder.

use crate::compare::compare_ignore_case;
use crate::path::{extension, file_name};

pub struct File<'a> {
    pub path: &'a [u8],
    pub is_folder: bool,
    pub is_hidden: bool,
}

/// `FileTypes` of `GuiFileBrowser.h`: what can be chosen.
const IMAGES: u8 = 1;
const MANUALS: u8 = 2;
const VIDEOS: u8 = 4;
const FILES: u8 = 16;
const FOLDERS: u8 = 8;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Drive,
    Folder,
    Image,
    Video,
    Document,
}

/// The files to show, by their place in the list. `extensions`: those that can be chosen among the other files, all of
/// them if it is empty.
pub fn entries(files: &[File], types: u8, extensions: &[&[u8]]) -> Vec<(usize, Kind)> {
    let mut shown: Vec<_> = files
        .iter()
        .enumerate()
        .filter(|(_, file)| !file.is_hidden)
        .collect();
    shown.sort_by(|a, b| compare_ignore_case(file_name(a.1.path), file_name(b.1.path)).cmp(&0));

    let folder = |path: &[u8]| {
        if path.ends_with(b":") {
            Kind::Drive
        } else {
            Kind::Folder
        }
    };
    let (folders, others): (Vec<_>, Vec<_>) =
        shown.into_iter().partition(|(_, file)| file.is_folder);
    let folders = folders
        .into_iter()
        .map(|(place, file)| (place, folder(file.path)));
    let others = others
        .into_iter()
        .filter_map(|(place, file)| Some((place, kind(file.path, types, extensions)?)));
    folders.chain(others).collect()
}

/// None if the file cannot be chosen.
fn kind(path: &[u8], types: u8, extensions: &[&[u8]]) -> Option<Kind> {
    let extension = extension(path, true).to_ascii_lowercase();
    let is_chosen = |kind: u8| types & kind != 0;
    if is_chosen(FILES) && (extensions.is_empty() || extensions.contains(&&*extension)) {
        return Some(Kind::Document);
    }
    match extension.as_slice() {
        b".mp4" | b".avi" | b".mkv" | b".webm" if is_chosen(VIDEOS) => Some(Kind::Video),
        b".pdf" | b".cbz" if is_chosen(MANUALS) => Some(Kind::Document),
        b".jpg" | b".png" | b".gif" | b".svg" if is_chosen(IMAGES) => Some(Kind::Image),
        _ => None,
    }
}

/// Whether the parent folder can be opened: the roots have none.
pub fn can_go_parent(path: &[u8]) -> bool {
    !path.is_empty() && path != b"/" && path != b"\\"
}

/// Whether a row is the chosen file: a folder is only chosen when folders are what is asked for.
pub fn is_selected(selected: &[u8], path: &[u8], is_folder: bool, types: u8) -> bool {
    selected == path && (!is_folder || types == FOLDERS)
}

/// The icon of a kind of row.
pub fn icon(kind: Kind) -> &'static str {
    match kind {
        Kind::Drive => "\u{F0A0} ",
        Kind::Folder => "\u{F07C} ",
        Kind::Image => "\u{F03E} ",
        Kind::Video => "\u{F03D} ",
        Kind::Document => "\u{F02D} ",
    }
}

/// What the start button does with the selected row.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum StartChoice {
    None,
    Current,
    Selected,
}

pub fn start_choice(selected: &[u8], types: u8, selected_is_folder: bool) -> StartChoice {
    if types == FOLDERS && selected.is_empty() {
        StartChoice::Current
    } else if !selected.is_empty() && (types == FOLDERS || !selected_is_folder) {
        StartChoice::Selected
    } else {
        StartChoice::None
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const FOLDERS: u8 = 8;
    const ALL: u8 = 255;

    #[test]
    fn choice() {
        let file = |path: &'static str, is_folder| File {
            path: path.as_bytes(),
            is_folder,
            is_hidden: path.contains("/."),
        };
        let files = [
            file("/a/b.PNG", false),
            file("/a/A.pdf", false),
            file("/a/z", true),
            file("/a/.c", true),
            file("/a/Y", true),
            file("/a/c.zip", false),
        ];
        let folders = [(4, Kind::Folder), (2, Kind::Folder)];
        assert_eq!(entries(&files, FOLDERS, &[]), folders);
        assert_eq!(entries(&files, IMAGES, &[])[2..], [(0, Kind::Image)]);
        assert_eq!(
            entries(&files, IMAGES | MANUALS, &[])[2..],
            [(1, Kind::Document), (0, Kind::Image)]
        );
        assert_eq!(
            entries(&files, FILES, &[b".zip"])[2..],
            [(5, Kind::Document)]
        );
        assert_eq!(entries(&files, FILES, &[]).len(), 5);
        assert_eq!(
            entries(&[file("D:", true)], FOLDERS, &[]),
            [(0, Kind::Drive)]
        );
    }
    #[test]
    fn roots_and_selection() {
        assert!(!can_go_parent(b""));
        assert!(!can_go_parent(b"/"));
        assert!(!can_go_parent(b"\\"));
        assert!(can_go_parent(b"/roms"));
        assert!(can_go_parent(b"C:"));
        assert!(is_selected(b"/a.png", b"/a.png", false, IMAGES));
        assert!(!is_selected(b"/a", b"/a", true, IMAGES));
        assert!(is_selected(b"/a", b"/a", true, FOLDERS));
        assert!(!is_selected(b"", b"/a", false, ALL));
    }

    #[test]
    fn start_button_choices() {
        assert_eq!(start_choice(b"", FOLDERS, false), StartChoice::Current);
        assert_eq!(start_choice(b"", ALL, false), StartChoice::None);
        assert_eq!(start_choice(b"/a", FOLDERS, true), StartChoice::Selected);
        assert_eq!(start_choice(b"/a", IMAGES, false), StartChoice::Selected);
        assert_eq!(start_choice(b"/a", IMAGES, true), StartChoice::None);
        assert_eq!(start_choice(b"/a", ALL, true), StartChoice::None);
        assert_eq!(icon(Kind::Drive), "\u{F0A0} ");
        assert_eq!(icon(Kind::Document), "\u{F02D} ");
    }
}
