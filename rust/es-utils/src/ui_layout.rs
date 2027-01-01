//! The layout of the dialogs and the small rules shared by the pages of the interface: the
//! password mask and size of a text row, the settings that follow the eco mode and the network
//! availability test. C++ keeps the components and translates the texts.

/// Where a dialog of the interface is placed and what size it takes.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Placement {
    pub width: f32,
    pub height: f32,
    pub x: f32,
    pub y: f32,
}

/// The two positions of an animation of a menu, from the bottom to its place.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Slide {
    pub from_x: f32,
    pub from_y: f32,
    pub to_x: f32,
    pub to_y: f32,
}

/// The size and the place of the file browser. Full-screen menus keep the place they have.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct FileBrowserLayout {
    pub width: f32,
    pub height: f32,
    pub x: f32,
    pub y: f32,
    pub set_position: bool,
}

fn centered(screen_width: f32, screen_height: f32, width: f32, height: f32) -> Placement {
    Placement {
        width,
        height,
        x: (screen_width - width) / 2.0,
        y: (screen_height - height) / 2.0,
    }
}

fn full_screen(screen_width: f32, screen_height: f32) -> Placement {
    centered(screen_width, screen_height, screen_width, screen_height)
}

/// The width that the wide dialogs share: the height has room for it first, then the width.
pub fn wide_dialog_width(screen_width: f32, screen_height: f32) -> f32 {
    (screen_height * 1.125).min(screen_width * 0.90)
}

/// A wide dialog, with a part of the height, or the whole screen.
pub fn wide_dialog_placement(
    screen_width: f32,
    screen_height: f32,
    height_ratio: f32,
    full_screen_menus: bool,
) -> Placement {
    if full_screen_menus {
        full_screen(screen_width, screen_height)
    } else {
        centered(
            screen_width,
            screen_height,
            wide_dialog_width(screen_width, screen_height),
            screen_height * height_ratio,
        )
    }
}

/// The place of a menu: in the middle of the screen, or a tenth and a half from the top.
pub fn menu_placement(
    screen_width: f32,
    screen_height: f32,
    width: f32,
    height: f32,
    full_screen_menus: bool,
) -> Placement {
    if full_screen_menus {
        centered(screen_width, screen_height, width, height)
    } else {
        Placement {
            width,
            height,
            x: (screen_width - width) / 2.0,
            y: screen_height * 0.15,
        }
    }
}

/// The animation of a settings menu, which comes from the middle of the screen to its place.
pub fn menu_slide(
    screen_width: f32,
    screen_height: f32,
    width: f32,
    height: f32,
    full_screen_menus: bool,
) -> Slide {
    let to = menu_placement(
        screen_width,
        screen_height,
        width,
        height,
        full_screen_menus,
    );
    if full_screen_menus {
        Slide {
            from_x: to.x,
            from_y: to.y,
            to_x: to.x,
            to_y: to.y,
        }
    } else {
        Slide {
            from_x: to.x,
            from_y: screen_height * 0.5,
            to_x: to.x,
            to_y: to.y,
        }
    }
}

/// The file browser keeps its width and takes 0.875 of the height, or the whole screen. In
/// full-screen mode it keeps its place, as it always did.
pub fn file_browser_layout(
    screen_width: f32,
    screen_height: f32,
    width: f32,
    full_screen_menus: bool,
) -> FileBrowserLayout {
    if full_screen_menus {
        FileBrowserLayout {
            width: screen_width,
            height: screen_height,
            x: 0.0,
            y: 0.0,
            set_position: false,
        }
    } else {
        let height = screen_height * 0.875;
        FileBrowserLayout {
            width,
            height,
            x: (screen_width - width) / 2.0,
            y: (screen_height - height) / 2.0,
            set_position: true,
        }
    }
}

/// The metadata editor: the whole screen, or a square taken from the height and 0.90 of the
/// width, with 0.82 of the height. The width was cut to whole pixels before the smallest one
/// was kept, as the old code did.
pub fn meta_data_placement(
    screen_width: f32,
    screen_height: f32,
    full_screen_menus: bool,
) -> Placement {
    if full_screen_menus {
        full_screen(screen_width, screen_height)
    } else {
        let width = (screen_height as i32).min((screen_width * 0.90) as i32) as f32;
        centered(screen_width, screen_height, width, screen_height * 0.82)
    }
}

/// What a password field shows: nine stars when it has a value, else the value.
pub const PASSWORD_MASK: &[u8] = b"*********";

/// The text shown when a text row is made.
pub fn input_text_shown(value: &[u8], password: bool) -> &[u8] {
    if password && !value.is_empty() {
        PASSWORD_MASK
    } else {
        value
    }
}

/// The text shown after an edit: a password is masked even when the new value is empty.
pub fn input_text_edited(value: &[u8], password: bool) -> &[u8] {
    if password {
        PASSWORD_MASK
    } else {
        value
    }
}

/// The text whose width is measured: two spaces are added at its end.
pub fn input_text_sized(text: &[u8]) -> Vec<u8> {
    let mut sized = text.to_vec();
    sized.extend_from_slice(b"  ");
    sized
}

/// What follows the eco mode: the limit of frames and the video previews.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct EcoMode {
    pub fps_limit: i32,
    pub video_previews: bool,
}

pub fn eco_mode(is_eco: bool) -> EcoMode {
    EcoMode {
        fps_limit: if is_eco { 30 } else { 0 },
        video_previews: !is_eco,
    }
}

/// The address of a computer that is not on a network.
pub const NOT_CONNECTED: &[u8] = b"NOT CONNECTED";

pub fn connected(ip_address: &[u8]) -> bool {
    ip_address != NOT_CONNECTED
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn dialogs_keep_their_sizes_and_their_places() {
        let full = wide_dialog_placement(1920.0, 1080.0, 0.875, true);
        assert_eq!(
            full,
            Placement {
                width: 1920.0,
                height: 1080.0,
                x: 0.0,
                y: 0.0
            }
        );
        let normal = wide_dialog_placement(1920.0, 1080.0, 0.875, false);
        assert_eq!((normal.width, normal.height), (1215.0, 945.0));
        assert_eq!((normal.x, normal.y), (352.5, 67.5));
        let narrow = wide_dialog_placement(800.0, 1080.0, 0.90, false);
        assert_eq!((narrow.width, narrow.height), (720.0, 972.0));
        assert_eq!(wide_dialog_width(1920.0, 1080.0), 1215.0);

        let menu = menu_placement(1920.0, 1080.0, 800.0, 600.0, false);
        assert_eq!((menu.x, menu.y), (560.0, 162.0));
        let center = menu_placement(1920.0, 1080.0, 800.0, 600.0, true);
        assert_eq!((center.x, center.y), (560.0, 240.0));
        let slide = menu_slide(1920.0, 1080.0, 800.0, 600.0, false);
        assert_eq!(
            slide,
            Slide {
                from_x: 560.0,
                from_y: 540.0,
                to_x: 560.0,
                to_y: 162.0
            }
        );
        let still = menu_slide(1920.0, 1080.0, 800.0, 600.0, true);
        assert_eq!((still.from_x, still.from_y), (560.0, 240.0));
        assert_eq!((still.to_x, still.to_y), (560.0, 240.0));

        let browser = file_browser_layout(1920.0, 1080.0, 800.0, false);
        assert_eq!(
            browser,
            FileBrowserLayout {
                width: 800.0,
                height: 945.0,
                x: 560.0,
                y: 67.5,
                set_position: true
            }
        );
        let browser_full = file_browser_layout(1920.0, 1080.0, 800.0, true);
        assert_eq!((browser_full.width, browser_full.height), (1920.0, 1080.0));
        assert!(!browser_full.set_position);

        let metadata = meta_data_placement(1920.0, 1080.0, false);
        assert_eq!(
            (metadata.width, metadata.height, metadata.x),
            (1080.0, 885.6, 420.0)
        );
        assert!((metadata.y - 97.2).abs() < 1e-3);
        let narrow_metadata = meta_data_placement(1000.0, 1080.0, false);
        assert_eq!(narrow_metadata.width, 900.0);
        let full_metadata = meta_data_placement(1920.0, 1080.0, true);
        assert_eq!(
            (full_metadata.width, full_metadata.height),
            (1920.0, 1080.0)
        );
        assert_eq!((full_metadata.x, full_metadata.y), (0.0, 0.0));
    }

    #[test]
    fn a_password_is_masked_and_measured_with_two_spaces() {
        assert_eq!(PASSWORD_MASK, b"*********");
        assert_eq!(input_text_shown(b"", true), b"");
        assert_eq!(input_text_shown(b"secret", true), b"*********");
        assert_eq!(input_text_shown(b"secret", false), b"secret");
        assert_eq!(input_text_shown(b"", false), b"");
        assert_eq!(input_text_edited(b"", true), b"*********");
        assert_eq!(input_text_edited(b"new", true), b"*********");
        assert_eq!(input_text_edited(b"new", false), b"new");
        assert_eq!(input_text_edited(b"", false), b"");
        assert_eq!(input_text_sized(b"value"), b"value  ");
        assert_eq!(input_text_sized(b""), b"  ");
    }

    #[test]
    fn eco_mode_limits_the_frames_and_stops_the_previews() {
        assert_eq!(
            eco_mode(true),
            EcoMode {
                fps_limit: 30,
                video_previews: false
            }
        );
        assert_eq!(
            eco_mode(false),
            EcoMode {
                fps_limit: 0,
                video_previews: true
            }
        );
    }

    #[test]
    fn a_network_needs_another_address_than_the_sentinel() {
        assert!(!connected(NOT_CONNECTED));
        assert!(connected(b"192.168.1.2"));
        assert!(connected(b""));
        assert!(connected(b"not connected"));
    }
}
