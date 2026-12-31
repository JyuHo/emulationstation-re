//! The window of the save states of a game: its tiles, and their order.

use crate::settings_page::{tr, Label};
use crate::theme_page::Shown;
use std::cmp::Reverse;

#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct SaveState {
    /// In seconds
    pub date: i64,
    /// `AUTO` for the one that the emulator makes when it closes
    pub slot: i32,
    /// 0 for the emulator that is used, then one number for each of the others
    pub emulator: i32,
    /// Each save goes to a new slot: only its date is shown
    pub is_incremental: bool,
}

const AUTO: i32 = -1;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    NewGame,
    /// Starts the game, that makes an automatic state when it closes
    NewAutoSave,
    AutoSave,
    Dated,
    Slot,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Tile {
    pub kind: Kind,
    /// Of the state, for the last three kinds
    pub place: usize,
}

/// The tiles: a new game first, then one emulator after the other, the newest state first.
/// `has_auto_save` when the game makes an automatic state.
pub fn tiles(states: &[SaveState], has_auto_save: bool) -> Vec<Tile> {
    let mut order: Vec<usize> = (0..states.len()).collect();
    order.sort_by_key(|place| {
        let state = &states[*place];
        let date = if state.is_incremental { state.date } else { 0 };
        (
            state.emulator,
            !state.is_incremental,
            Reverse(date),
            state.slot,
        )
    });

    let new = |kind| Tile { kind, place: 0 };
    let mut tiles = vec![new(Kind::NewGame)];
    if has_auto_save && states.iter().all(|state| state.slot != AUTO) {
        tiles.push(new(Kind::NewAutoSave));
    }
    tiles.extend(order.into_iter().map(|place| {
        let state = &states[place];
        let kind = match state.slot {
            AUTO => Kind::AutoSave,
            _ if state.is_incremental => Kind::Dated,
            _ => Kind::Slot,
        };
        Tile { kind, place }
    }));
    tiles
}

/// The numbers of the emulators of the states: 0 for the one that is used, then one number for each
/// other layout, in the order they are met.
type EmulatorKey = (Vec<u8>, Vec<u8>, Vec<u8>, Vec<u8>);

#[derive(Default)]
pub struct EmulatorNumbers {
    others: Vec<EmulatorKey>,
}

impl EmulatorNumbers {
    /// `is_active` is true for the emulator that the game uses. The key is what `equals` compares.
    pub fn of(&mut self, key: [&[u8]; 4], is_active: bool) -> i32 {
        if is_active {
            return 0;
        }
        let wanted = (
            key[0].to_vec(),
            key[1].to_vec(),
            key[2].to_vec(),
            key[3].to_vec(),
        );
        if let Some(place) = self.others.iter().position(|other| *other == wanted) {
            return 1 + place as i32;
        }
        self.others.push(wanted);
        self.others.len() as i32
    }
}

/// What a tile says of the emulator of its state, when it is not the one that is used.
pub fn emulator_name(emulator: &[u8], core: &[u8]) -> Vec<u8> {
    if core.is_empty() || core == emulator {
        emulator.into()
    } else {
        [emulator, b": ", core].concat()
    }
}

pub struct GridTheme<'a> {
    pub slots: i32,
    pub screen_width: f32,
    pub screen_height: f32,
    pub font_size: f32,
    pub font_path: &'a [u8],
    pub selector_color: u32,
    pub text_color: u32,
    pub selected_color: u32,
}

/// The inline theme of the save-state grid.
pub fn grid_theme(theme: &GridTheme) -> Vec<u8> {
    let cell_proportion = 1.77_f32;
    let screen_proportion = theme.screen_width / theme.screen_height;
    let min_side = theme.screen_width.min(theme.screen_height);
    let sh = theme.font_size / min_side;
    let auto_layout = theme.slots as f32 * screen_proportion / cell_proportion;

    let mut out = Vec::new();
    out.extend_from_slice(
        b"<theme defaultView=\"Tiles\"><formatVersion>7</formatVersion><view name = \"grid\"><imagegrid name=\"gamegrid\">  <margin>0.01 0.02</margin>  <padding>0 0</padding>  <scrollDirection>horizontal</scrollDirection>  <autoLayout>",
    );
    out.extend_from_slice(format!("{auto_layout:.6}").as_bytes());
    out.extend_from_slice(
        b" 1</autoLayout>  <autoLayoutSelectedZoom>1</autoLayoutSelectedZoom>  <animateSelection>false</animateSelection>  <centerSelection>false</centerSelection></imagegrid><gridtile name=\"default\">  <backgroundColor>FFFFFF00</backgroundColor>  <padding>8 8</padding>  <imageColor>FFFFFFFF</imageColor></gridtile><gridtile name=\"selected\">  <backgroundColor>",
    );
    out.extend_from_slice(format!("{:08X}", theme.selector_color).as_bytes());
    out.extend_from_slice(b"</backgroundColor></gridtile><text name=\"gridtile\">  <color>");
    out.extend_from_slice(format!("{:08X}", theme.text_color).as_bytes());
    out.extend_from_slice(b"</color>  <backgroundColor>00000000</backgroundColor>  <fontPath>");
    out.extend_from_slice(theme.font_path);
    out.extend_from_slice(b"</fontPath>  <fontSize>");
    out.extend_from_slice(format!("{sh:.6}").as_bytes());
    out.extend_from_slice(
        b"</fontSize>  <alignment>center</alignment>  <singleLineScroll>false</singleLineScroll>  <size>1 0.30</size></text><text name=\"gridtile:selected\">  <color>",
    );
    out.extend_from_slice(format!("{:08X}", theme.selected_color).as_bytes());
    out.extend_from_slice(
        b"</color></text><image name=\"gridtile.image\">  <linearSmooth>true</linearSmooth>  <color>D0D0D0D0</color>  <roundCorners>0.02</roundCorners></image><image name=\"gridtile.image:selected\">  <color>FFFFFFFF</color></image></view></theme>",
    );
    out
}

fn put(out: &mut dyn FnMut(Shown), text: &[u8]) {
    out(Shown {
        text,
        is_translated: false,
    });
}

fn say(out: &mut dyn FnMut(Shown), label: Label) {
    out(label.into());
}

/// The title written at the top of a tile: nothing for a dated state, the automatic save or the slot.
pub fn tile_title(kind: Kind, slot: i32, out: &mut dyn FnMut(Shown)) {
    match kind {
        Kind::AutoSave => {
            say(out, tr("AUTO SAVE"));
            put(out, b"\r\n");
        }
        Kind::Slot => {
            say(out, tr("SLOT"));
            put(out, b" ");
            let number = slot.to_string();
            put(out, number.as_bytes());
            put(out, b"\r\n");
        }
        _ => {}
    }
}

/// The picture of a tile: its screenshot, or the image of the game when it has none.
pub fn tile_picture<'a>(screenshot: &'a [u8], game: &'a [u8]) -> &'a [u8] {
    if screenshot.is_empty() {
        game
    } else {
        screenshot
    }
}

/// The rows and columns of the save state window.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct WindowLayout {
    pub col0: f32,
    pub col2: f32,
    pub row0: f32,
    pub row1: f32,
    pub row2: f32,
    pub row4: f32,
}

/// The height of the help bar, as `Math::round` makes it.
fn help_height(letter_height: f32) -> f32 {
    ((letter_height * 1.25 + 0.5) as i32) as f32
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct WindowInputs {
    pub size_height: f32,
    pub screen_height: f32,
    pub origin_y: f32,
    pub has_title: bool,
    pub title_height: f32,
    pub show_help: bool,
    pub help_y: f32,
    pub help_letter_height: f32,
}

pub fn window_layout(input: &WindowInputs) -> WindowLayout {
    let mut help_size = 0.02;
    if input.show_help {
        let height = help_height(input.help_letter_height);
        let help_top = input.help_y - (height * input.origin_y);
        let help_span = input.screen_height - help_top;
        help_size = help_span / input.size_height + 0.06;
    }
    WindowLayout {
        col0: 0.01,
        col2: 0.01,
        row0: 0.02,
        row1: if input.has_title {
            input.title_height / input.size_height
        } else {
            0.0
        },
        row2: 0.02,
        row4: help_size,
    }
}

/// The animation that opens the window from the bottom of the screen.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct CenterAnimation {
    pub width: f32,
    pub height: f32,
    pub from_x: f32,
    pub from_y: f32,
    pub to_x: f32,
    pub to_y: f32,
}

pub fn center_animation(screen_width: f32, screen_height: f32) -> CenterAnimation {
    let height = screen_height * 0.40;
    CenterAnimation {
        width: screen_width,
        height,
        from_x: 0.0,
        from_y: screen_height,
        to_x: 0.0,
        to_y: screen_height - height,
    }
}

/// What a key asks the save state window to do.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Action {
    None,
    Close,
    Launch,
    Delete,
    Copy,
}

pub fn input_action(is_down: bool, back_or_l3: bool, ok: bool, y: bool, x: bool) -> Action {
    if !is_down {
        return Action::None;
    }
    if back_or_l3 {
        Action::Close
    } else if ok {
        Action::Launch
    } else if y {
        Action::Delete
    } else if x {
        Action::Copy
    } else {
        Action::None
    }
}

/// The slot to copy a state to: the next free one, or the first slot of its configuration.
pub fn copy_slot(next_free: i32, first_slot: i32, has_config: bool) -> Option<i32> {
    let slot = if next_free < 0 && has_config {
        first_slot
    } else {
        next_free
    };
    (slot >= 0).then_some(slot)
}

/// Whether a tile has a file that can be removed or copied.
pub fn has_file(has_tile: bool, has_file_name: bool) -> bool {
    has_tile && has_file_name
}

/// Whether a state is incremental.
pub fn is_incremental(
    can_increment: bool,
    has_config: bool,
    config_incremental: bool,
    repository_incremental: bool,
) -> bool {
    if can_increment && has_config {
        config_incremental
    } else {
        repository_incremental
    }
}

/// Whether the window shows the automatic save of the emulator.
pub fn has_auto_save(repository_supports: bool, setting_is_one: bool) -> bool {
    repository_supports && setting_is_one
}

#[cfg(test)]
mod tests {
    use super::*;

    fn state(emulator: i32, is_incremental: bool, date: i64, slot: i32) -> SaveState {
        SaveState {
            date,
            slot,
            emulator,
            is_incremental,
        }
    }

    #[test]
    fn the_emulator_that_is_used_comes_first() {
        let states = [
            state(1, true, 9, 1),
            state(0, true, 1, 5),
            state(0, true, 2, 9),
            state(0, true, 2, 8),
            state(2, false, 1, 7),
            state(2, false, 5, 9),
            state(2, false, 3, -1),
        ];
        let tiles = tiles(&states, true);
        assert_eq!(tiles[0].kind, Kind::NewGame);
        let places: Vec<_> = tiles[1..].iter().map(|tile| tile.place).collect();
        assert_eq!(places, [3, 2, 1, 0, 6, 4, 5]);
        let kinds: Vec<_> = tiles[4..].iter().map(|tile| tile.kind).collect();
        assert_eq!(kinds, [Kind::Dated, Kind::AutoSave, Kind::Slot, Kind::Slot]);
    }

    #[test]
    fn an_automatic_state_can_be_started() {
        let kinds = |states: &[SaveState], has_auto_save| -> Vec<Kind> {
            let tiles = tiles(states, has_auto_save);
            tiles.iter().map(|tile| tile.kind).collect()
        };
        assert_eq!(kinds(&[], true), [Kind::NewGame, Kind::NewAutoSave]);
        assert_eq!(kinds(&[], false), [Kind::NewGame]);
        let auto = [state(0, true, 1, AUTO)];
        assert_eq!(kinds(&auto, true), [Kind::NewGame, Kind::AutoSave]);
    }

    #[test]
    fn a_core_can_have_the_name_of_its_emulator() {
        assert_eq!(emulator_name(b"libretro", b"snes9x"), b"libretro: snes9x");
        assert_eq!(emulator_name(b"ppsspp", b"ppsspp"), b"ppsspp");
        assert_eq!(emulator_name(b"pcsx2", b""), b"pcsx2");
    }

    #[test]
    fn the_other_emulators_have_numbers_in_order() {
        let mut numbers = EmulatorNumbers::default();
        assert_eq!(numbers.of([b"d", b"e", b"c", b"f"], true), 0);
        assert_eq!(numbers.of([b"d", b"e1", b"c1", b"f1"], false), 1);
        assert_eq!(numbers.of([b"d", b"e2", b"c2", b"f2"], false), 2);
        assert_eq!(numbers.of([b"d", b"e1", b"c1", b"f1"], false), 1);
        assert_eq!(numbers.of([b"d", b"e3", b"c2", b"f2"], false), 3);
        assert_eq!(numbers.of([b"d", b"e", b"c", b"f"], true), 0);
    }

    #[test]
    fn the_grid_theme_keeps_the_menu_colors() {
        let xml = String::from_utf8(grid_theme(&GridTheme {
            slots: 6,
            screen_width: 1920.0,
            screen_height: 1080.0,
            font_size: 24.0,
            font_path: b"/fonts/a.ttf",
            selector_color: 0x1234_ABCD,
            text_color: 0x00FF_00FF,
            selected_color: 0x0000_00FF,
        }))
        .unwrap();
        assert!(xml.contains("<autoLayout>6.026366 1</autoLayout>"));
        assert!(xml.contains("<backgroundColor>1234ABCD</backgroundColor>"));
        assert!(xml.contains("<color>00FF00FF</color>"));
        assert!(xml.contains("<fontPath>/fonts/a.ttf</fontPath>"));
        assert!(xml.contains("<fontSize>0.022222</fontSize>"));
        assert!(xml.contains("<color>000000FF</color>"));
    }
    fn text(out: impl FnOnce(&mut dyn FnMut(Shown))) -> String {
        let mut bytes = Vec::new();
        let mut append = |piece: Shown| {
            if piece.is_translated {
                bytes.extend_from_slice(b"_");
            }
            bytes.extend_from_slice(piece.text);
        };
        out(&mut append);
        String::from_utf8(bytes).unwrap()
    }

    #[test]
    fn save_state_window_rules() {
        assert_eq!(
            text(|out| tile_title(Kind::AutoSave, 3, out)),
            "_AUTO SAVE\r\n"
        );
        assert_eq!(text(|out| tile_title(Kind::Slot, 3, out)), "_SLOT 3\r\n");
        assert_eq!(text(|out| tile_title(Kind::Dated, 2, out)), "");
        assert_eq!(text(|out| tile_title(Kind::NewGame, 0, out)), "");
        assert_eq!(tile_picture(b"", b"game.png"), b"game.png");
        assert_eq!(tile_picture(b"shot.png", b"game.png"), b"shot.png");

        let no_help = window_layout(&WindowInputs {
            size_height: 400.0,
            screen_height: 1080.0,
            origin_y: 0.5,
            has_title: true,
            title_height: 40.0,
            show_help: false,
            help_y: 0.0,
            help_letter_height: 0.0,
        });
        assert_eq!(no_help.col0, 0.01);
        assert_eq!(no_help.col2, 0.01);
        assert_eq!(no_help.row0, 0.02);
        assert_eq!(no_help.row1, 0.1);
        assert_eq!(no_help.row2, 0.02);
        assert_eq!(no_help.row4, 0.02);
        // letter height 20 -> round(25) = 25; top = 900 - 25 * 0.5 = 887.5; span = 192.5; / 400 + 0.06
        let with_help = window_layout(&WindowInputs {
            size_height: 400.0,
            screen_height: 1080.0,
            origin_y: 0.5,
            has_title: false,
            title_height: 40.0,
            show_help: true,
            help_y: 900.0,
            help_letter_height: 20.0,
        });
        assert_eq!(with_help.row4, 192.5 / 400.0 + 0.06);
        assert_eq!(with_help.row1, 0.0);
        assert_eq!(help_height(20.0), 25.0);
        assert_eq!(help_height(20.4), 26.0);

        let animation = center_animation(1920.0, 1080.0);
        assert_eq!(
            animation,
            CenterAnimation {
                width: 1920.0,
                height: 432.0,
                from_x: 0.0,
                from_y: 1080.0,
                to_x: 0.0,
                to_y: 648.0,
            }
        );

        assert_eq!(input_action(false, true, true, true, true), Action::None);
        assert_eq!(input_action(true, true, true, true, true), Action::Close);
        assert_eq!(input_action(true, false, true, true, true), Action::Launch);
        assert_eq!(input_action(true, false, false, true, true), Action::Delete);
        assert_eq!(input_action(true, false, false, false, true), Action::Copy);
        assert_eq!(input_action(true, false, false, false, false), Action::None);

        assert_eq!(copy_slot(2, 5, true), Some(2));
        assert_eq!(copy_slot(-1, 5, true), Some(5));
        assert_eq!(copy_slot(-1, 5, false), None);
        assert_eq!(copy_slot(-1, -3, true), None);
        assert!(has_file(true, true));
        assert!(!has_file(true, false));
        assert!(!has_file(false, true));
        assert!(is_incremental(true, true, true, false));
        assert!(!is_incremental(true, true, false, true));
        assert!(is_incremental(true, false, false, true));
        assert!(!is_incremental(false, true, true, false));
        assert!(has_auto_save(true, true));
        assert!(!has_auto_save(true, false));
        assert!(!has_auto_save(false, true));
    }
}
