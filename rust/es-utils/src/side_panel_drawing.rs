//! What is drawn in the panel shown at the left of a game, under its texts and over its pictures.

use crate::side_panel::{Layout, Page};

const LINE: u32 = 0xFFFF_FF12;
const FRAME: u32 = 0xFFFF_FF20;
const TRACK: u32 = 0xFFFF_FF18;

/// A rectangle, that goes from the top color to the bottom one. `radius` is 0 for right corners.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Shape {
    pub place: [f32; 2],
    pub size: [f32; 2],
    pub radius: f32,
    pub top: u32,
    pub bottom: u32,
}

/// What the page shows now.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct State {
    pub height: f32,
    /// Of the bar behind the selected row, then of its text
    pub selector: u32,
    pub selected: u32,
    pub warning: u32,
    /// The rows are counted from the first one that is seen. Less than 0: there is none
    pub selected_row: i32,
    pub volume_row: i32,
    /// In percent, and less than 0 if they are not known
    pub volume: i32,
    pub ram: i32,
    pub vram: i32,
    /// The saves that are seen
    pub saves: i32,
    /// The first of them makes a new one
    pub has_new_save: bool,
    /// ES asks if a save is to be deleted
    pub is_deleting: bool,
    pub page: Page,
}

fn plain(x: f32, y: f32, width: f32, height: f32, color: u32) -> Shape {
    rounded(x, y, width, height, 0.0, color)
}

fn rounded(x: f32, y: f32, width: f32, height: f32, radius: f32, color: u32) -> Shape {
    Shape {
        place: [x, y],
        size: [width, height],
        radius,
        top: color,
        bottom: color,
    }
}

fn with_opacity(color: u32, opacity: u32) -> u32 {
    color & 0xFFFF_FF00 | opacity
}

/// `buttons`: how many each shortcut has, for those that are seen.
pub fn under(layout: &Layout, state: &State, buttons: &[u32]) -> Vec<Shape> {
    let Layout {
        width,
        padding,
        rows_y,
        row_height,
        ..
    } = *layout;
    let inside = width - 2.0 * padding;
    let header = layout.header_height - padding * 0.45;
    let footer = state.height - layout.footer_height + padding * 0.45;
    let mut shapes = vec![
        // The game is seen through the panel, more at the bottom
        Shape {
            bottom: 0x0A0B_11D2,
            ..plain(0.0, 0.0, width, state.height, 0x0A0B_11F0)
        },
        plain(width - 1.0, 0.0, 1.0, state.height, TRACK),
        plain(
            0.0,
            0.0,
            3.0,
            state.height,
            with_opacity(state.selector, 0xA0),
        ),
        plain(padding, header, inside, 1.0, FRAME),
        plain(
            padding,
            header,
            46.0,
            1.0,
            with_opacity(state.selector, 0xE0),
        ),
        plain(padding, footer, inside, 1.0, LINE),
    ];

    if state.selected_row >= 0 {
        let y = rows_y + state.selected_row as f32 * row_height;
        let x = padding * 0.45;
        let (bar, edge) = if state.is_deleting {
            (state.warning, state.warning)
        } else {
            (state.selector, state.selected)
        };
        let bar = with_opacity(bar, 0x55);
        let bar_width = width - padding * 0.9;
        shapes.extend([
            rounded(
                x,
                y + row_height * 0.08,
                bar_width,
                row_height * 0.84,
                10.0,
                bar,
            ),
            rounded(x, y + row_height * 0.22, 3.0, row_height * 0.56, 1.5, edge),
        ]);
    }

    match state.page {
        Page::Main => {
            if state.volume_row >= 0 {
                let y = rows_y + state.volume_row as f32 * row_height + row_height * 0.76;
                shapes.push(rounded(padding, y, inside, 3.0, 1.5, 0xFFFF_FF22));
                let filled = inside * state.volume as f32 / 100.0;
                if filled > 0.0 {
                    shapes.push(rounded(padding, y, filled, 3.0, 1.5, state.selector));
                }
            }
            if state.ram >= 0 || state.vram >= 0 {
                let y = layout.memory_y - padding * 0.3;
                shapes.push(plain(padding, y, inside, 1.0, LINE));
            }
            for (percent, y) in [(state.ram, layout.memory_y), (state.vram, layout.vram_y)] {
                if percent < 0 {
                    continue;
                }
                let y = y + layout.memory_height + 2.0;
                shapes.push(rounded(padding, y, inside, 4.0, 2.0, TRACK));
                let filled = inside * percent.min(100) as f32 / 100.0;
                if filled > 0.0 {
                    shapes.push(rounded(padding, y, filled, 4.0, 2.0, state.selector));
                }
            }
        }
        Page::Shortcuts if layout.icon > 0.0 => put_pluses(layout, buttons, &mut shapes),
        Page::SaveStates if layout.thumb[0] > 0.0 => put_thumbs(layout, state, &mut shapes),
        _ => {}
    }
    shapes
}

/// The "+" between the buttons of a shortcut.
fn put_pluses(layout: &Layout, buttons: &[u32], shapes: &mut Vec<Shape>) {
    const COLOR: u32 = 0xFFFF_FF66;
    let gap = layout.icon_gap;
    let height = layout.shortcut_height;
    for (row, count) in buttons.iter().enumerate() {
        let y = layout.rows_y + row as f32 * height + height * 0.5;
        for button in 1..*count {
            let step = (button - 1) as f32 * (layout.icon + gap);
            let x = layout.padding + step + layout.icon + gap * 0.5;
            shapes.extend([
                plain(x - gap * 0.35, y - 1.0, gap * 0.7, 2.0, COLOR),
                plain(x - 1.0, y - gap * 0.35, 2.0, gap * 0.7, COLOR),
            ]);
        }
    }
}

fn thumb_y(layout: &Layout, row: i32) -> f32 {
    layout.rows_y + row as f32 * layout.row_height + (layout.row_height - layout.thumb[1]) * 0.5
}

/// The boxes behind the pictures of the saves. The one that makes a new save has a "+".
fn put_thumbs(layout: &Layout, state: &State, shapes: &mut Vec<Shape>) {
    let [width, height] = layout.thumb;
    for row in 0..state.saves {
        let y = thumb_y(layout, row);
        shapes.push(plain(layout.padding, y, width, height, 0x0000_0066));
        if row == 0 && state.has_new_save {
            let x = layout.padding + width * 0.5;
            let y = y + height * 0.5;
            let arm = width.min(height) * 0.18;
            shapes.extend([
                plain(x - arm, y - 1.0, arm * 2.0, 2.0, state.selector),
                plain(x - 1.0, y - arm, 2.0, arm * 2.0, state.selector),
            ]);
        }
    }
}

/// The frames of the pictures of the saves: over them, as they can fill their box.
pub fn over(layout: &Layout, state: &State) -> Vec<Shape> {
    let [width, height] = layout.thumb;
    if state.page != Page::SaveStates || width <= 0.0 {
        return Vec::new();
    }
    let x = layout.padding;
    let frames = (0..state.saves).flat_map(|row| {
        let y = thumb_y(layout, row);
        [
            plain(x - 1.0, y - 1.0, width + 2.0, 1.0, FRAME),
            plain(x - 1.0, y + height, width + 2.0, 1.0, FRAME),
            plain(x - 1.0, y, 1.0, height, FRAME),
            plain(x + width, y, 1.0, height, FRAME),
        ]
    });
    frames.collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    const LAYOUT: Layout = Layout {
        width: 400.0,
        padding: 20.0,
        title_height: 30.0,
        game_height: 20.0,
        hint_height: 20.0,
        header_height: 100.0,
        footer_height: 60.0,
        rows_y: 110.0,
        row_height: 50.0,
        text_height: 20.0,
        thumb: [60.0, 40.0],
        save_x: 90.0,
        save_width: 200.0,
        save_height: 20.0,
        shortcut_height: 40.0,
        shortcut_label_height: 20.0,
        icon: 30.0,
        icon_gap: 10.0,
        first_shortcut: 0,
        seen_shortcuts: 2,
        memory_y: 600.0,
        memory_height: 18.0,
        vram_y: 630.0,
    };
    const STATE: State = State {
        height: 720.0,
        selector: 0x1122_33FF,
        selected: 0xFFFF_FFFF,
        warning: 0xFF00_00FF,
        selected_row: -1,
        volume_row: -1,
        volume: 50,
        ram: -1,
        vram: -1,
        saves: 0,
        has_new_save: false,
        is_deleting: false,
        page: Page::Main,
    };
    /// The panel itself and its lines
    const ALWAYS: usize = 6;

    #[test]
    fn main_page() {
        let empty = under(&LAYOUT, &STATE, &[]);
        assert_eq!(empty.len(), ALWAYS);
        assert_eq!((empty[0].top, empty[0].bottom), (0x0A0B_11F0, 0x0A0B_11D2));

        let state = State {
            selected_row: 1,
            volume_row: 0,
            ram: 130,
            vram: 0,
            ..STATE
        };
        let shapes = under(&LAYOUT, &state, &[]);
        assert_eq!(shapes[ALWAYS].place, [9.0, 164.0]);
        assert_eq!(
            (shapes[ALWAYS].top, shapes[ALWAYS + 1].top),
            (0x1122_3355, 0xFFFF_FFFF)
        );
        assert_eq!(
            (shapes[ALWAYS + 2].size[0], shapes[ALWAYS + 3].size[0]),
            (360.0, 180.0)
        );
        // The memory in use never goes out of its bar, and an empty one has nothing in it
        assert_eq!(shapes[ALWAYS + 6].size[0], 360.0);
        assert_eq!(shapes.len(), ALWAYS + 8);

        let asks = State {
            selected_row: 0,
            is_deleting: true,
            ..STATE
        };
        assert_eq!(under(&LAYOUT, &asks, &[])[ALWAYS].top, 0xFF00_0055);
    }

    #[test]
    fn other_pages() {
        let state = State {
            page: Page::Shortcuts,
            ..STATE
        };
        let shapes = under(&LAYOUT, &state, &[1, 3, 0]);
        assert_eq!(shapes.len(), ALWAYS + 4);
        assert_eq!(shapes[ALWAYS].place, [51.5, 169.0]);

        let state = State {
            page: Page::SaveStates,
            saves: 2,
            has_new_save: true,
            ..STATE
        };
        assert_eq!(under(&LAYOUT, &state, &[]).len(), ALWAYS + 4);
        assert_eq!(
            (over(&LAYOUT, &state).len(), over(&LAYOUT, &STATE).len()),
            (8, 0)
        );
        let no_room = Layout {
            thumb: [0.0; 2],
            ..LAYOUT
        };
        assert_eq!(
            (
                under(&no_room, &state, &[]).len(),
                over(&no_room, &state).len()
            ),
            (ALWAYS, 0)
        );
    }
}
