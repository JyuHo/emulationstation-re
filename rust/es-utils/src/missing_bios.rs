//! The BIOS files that the emulators miss, as `batocera-systems` tells them.

use crate::case;
use crate::settings_page::{tr, Label};

/// `INVALID` if the file is there but is not the right one, else `MISSING` or `UNTESTED`.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Missing {
    pub status: Vec<u8>,
    /// `-` if there are several, or none.
    pub md5: Vec<u8>,
    pub path: Vec<u8>,
}

#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct System {
    pub name: Vec<u8>,
    pub files: Vec<Missing>,
}

fn missing(line: &[u8]) -> Option<Missing> {
    let mut words = line.splitn(3, |byte| *byte == b' ').map(<[u8]>::to_vec);
    Some(Missing {
        status: words.next()?,
        md5: words.next()?,
        path: words.next()?,
    })
}

/// Reads the answer of the script: `> system`, then `status md5 path` for each file.
pub fn read(lines: &[&[u8]]) -> Vec<System> {
    let mut systems: Vec<System> = Vec::new();
    for line in lines {
        if let Some(name) = line.strip_prefix(b"> ") {
            systems.push(System {
                name: name.into(),
                files: Vec::new(),
            });
        } else if let (Some(system), Some(file)) = (systems.last_mut(), missing(line)) {
            system.files.push(file);
        }
    }
    systems
}

/// What follows the status of a file.
pub fn after_status(md5: &[u8]) -> Vec<u8> {
    match md5 {
        b"" | b"-" => Vec::new(),
        _ => [b" - MD5: ", md5].concat(),
    }
}

/// The name that a browser shows: the first byte in uppercase, the rest in lowercase.
fn proper(value: &[u8]) -> Vec<u8> {
    if value.len() <= 1 {
        return case::upper(value);
    }
    let mut out = case::upper(&value[..1]);
    out.extend(case::lower(&value[1..]));
    out
}

/// The name of a group of the BIOS page, or nothing when the group is left out.
/// `known` holds the name and the full name of each system of ES, in their order.
pub fn page_group<'a>(
    bios_name: &[u8],
    known: impl IntoIterator<Item = (&'a [u8], &'a [u8])>,
    only_installed: bool,
) -> Option<Vec<u8>> {
    let mut name = proper(bios_name);
    let mut is_known = false;
    for (system_name, full_name) in known {
        if system_name == bios_name {
            is_known = true;
            name = full_name.to_vec();
        }
    }
    if !is_known && only_installed {
        None
    } else {
        Some(name)
    }
}

/// The icon of a file of the BIOS page.
pub fn file_icon(status: &[u8]) -> &'static str {
    if status == b"INVALID" {
        "\u{F071}"
    } else {
        "\u{F127}"
    }
}

pub fn empty_label() -> Label {
    tr("NO MISSING BIOS")
}

pub fn none_found_label() -> Label {
    tr("NO MISSING BIOS FILES")
}

/// Where the BIOS page is on the screen.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Placement {
    pub width: f32,
    pub height: f32,
    pub x: f32,
    pub y: f32,
}

pub fn placement(screen_width: f32, screen_height: f32, full_screen: bool) -> Placement {
    let (width, height) = if full_screen {
        (screen_width, screen_height)
    } else {
        (
            (screen_height as i32).max((screen_width * 0.65) as i32) as f32,
            screen_height * 0.875,
        )
    };
    Placement {
        width,
        height,
        x: (screen_width - width) / 2.0,
        y: (screen_height - height) / 2.0,
    }
}

/// The rows of the BIOS page.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Rows {
    pub row0: f32,
    pub row1: f32,
    pub row3: f32,
}

pub fn rows(
    size_height: f32,
    screen_height: f32,
    title_height: f32,
    has_tabs: bool,
    buttons_height: f32,
) -> Rows {
    let space = size_height * 0.03;
    Rows {
        row0: title_height + space + screen_height * 0.05,
        row1: if has_tabs {
            title_height * 2.0
        } else {
            0.00001
        },
        row3: buttons_height,
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Key {
    None,
    Close,
    Refresh,
}

pub fn key_action(is_down: bool, back: bool, start: bool) -> Key {
    if !is_down {
        Key::None
    } else if back {
        Key::Close
    } else if start {
        Key::Refresh
    } else {
        Key::None
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reads_the_files_of_each_system() {
        let lines: [&[u8]; 7] = [
            b"MISSING - bios/lost.bin",
            b"> snes",
            b"MISSING - bios/one file.bin",
            b"INVALID 0123 bios/two.bin",
            b"bad line",
            b"> empty",
            b"> snes",
        ];
        let systems = read(&lines);
        let names: Vec<&[u8]> = systems.iter().map(|system| &system.name[..]).collect();
        assert_eq!(names, [b"snes".as_slice(), b"empty", b"snes"]);
        assert_eq!(systems[0].files.len(), 2);
        assert_eq!(systems[0].files[0].path, b"bios/one file.bin");
        assert_eq!(systems[0].files[1].status, b"INVALID");
        assert!(systems[1].files.is_empty());
    }

    #[test]
    fn a_known_sum_follows_the_status() {
        assert_eq!(after_status(b"0123"), b" - MD5: 0123");
        assert_eq!(after_status(b"-"), b"");
        assert_eq!(after_status(b""), b"");
    }
    #[test]
    fn bios_page_rules() {
        let known: [(&[u8], &[u8]); 2] = [(b"snes", b"Super Nintendo"), (b"nes", b"Nintendo")];
        assert_eq!(
            page_group(b"snes", known.iter().copied(), true),
            Some(b"Super Nintendo".to_vec())
        );
        assert_eq!(page_group(b"gba", known.iter().copied(), true), None);
        assert_eq!(
            page_group(b"GBA", known.iter().copied(), false),
            Some(b"Gba".to_vec())
        );
        assert_eq!(
            page_group(b"gba", known.iter().copied(), false),
            Some(b"Gba".to_vec())
        );
        // the last system with the name gives the full name
        let twice: [(&[u8], &[u8]); 2] = [(b"snes", b"First"), (b"snes", b"Second")];
        assert_eq!(
            page_group(b"snes", twice.iter().copied(), true),
            Some(b"Second".to_vec())
        );
        assert_eq!(file_icon(b"INVALID"), "\u{F071}");
        assert_eq!(file_icon(b"MISSING"), "\u{F127}");
        assert_eq!(file_icon(b"UNTESTED"), "\u{F127}");
        assert_eq!(empty_label().text, "NO MISSING BIOS");
        assert_eq!(none_found_label().text, "NO MISSING BIOS FILES");

        let full = placement(1920.0, 1080.0, true);
        assert_eq!(
            full,
            Placement {
                width: 1920.0,
                height: 1080.0,
                x: 0.0,
                y: 0.0
            }
        );
        let small = placement(1920.0, 1080.0, false);
        assert_eq!((small.width, small.height), (1248.0, 945.0));
        assert_eq!((small.x, small.y), (336.0, 67.5));
        let narrow = placement(1000.0, 1080.0, false);
        assert_eq!(narrow.width, 1080.0);

        let page = rows(900.0, 1080.0, 30.0, true, 50.0);
        assert_eq!(page.row0, 30.0 + 27.0 + 54.0);
        assert_eq!(page.row1, 60.0);
        assert_eq!(page.row3, 50.0);
        assert_eq!(rows(900.0, 1080.0, 30.0, false, 50.0).row1, 0.00001);

        assert_eq!(key_action(false, true, true), Key::None);
        assert_eq!(key_action(true, true, true), Key::Close);
        assert_eq!(key_action(true, false, true), Key::Refresh);
        assert_eq!(key_action(true, false, false), Key::None);
    }
}
