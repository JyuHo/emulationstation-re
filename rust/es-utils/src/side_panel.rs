//! The panel shown at the left of a game that runs: the place of what it has.

/// Which part of the panel is shown: `Page` of `GuiControlCenter.h`.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(u8)]
pub enum Page {
    #[default]
    Main,
    SaveStates,
    Shortcuts,
}

/// What the panel shows, and the heights of its fonts.
#[derive(Clone, Copy, Debug, Default)]
#[repr(C)]
pub struct Content {
    pub screen: [f32; 2],
    pub title_font: f32,
    pub game_font: f32,
    pub hint_font: f32,
    pub row_font: f32,
    pub memory_font: f32,
    pub save_font: f32,
    pub shortcut_font: f32,
    pub hint_lines: i32,
    /// Of the page, 1 at least
    pub rows: i32,
    pub shortcuts: i32,
    /// The first shortcut that is seen
    pub first_shortcut: i32,
    pub page: Page,
    pub has_game: bool,
    pub has_ram: bool,
    pub has_vram: bool,
}

/// All in pixels, from the top left of the screen.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Layout {
    pub width: f32,
    pub padding: f32,
    pub title_height: f32,
    pub game_height: f32,
    pub hint_height: f32,
    /// With their margins
    pub header_height: f32,
    pub footer_height: f32,
    pub rows_y: f32,
    pub row_height: f32,
    /// Of the texts of the main page
    pub text_height: f32,
    pub thumb: [f32; 2],
    /// Beside the thumbnail
    pub save_x: f32,
    pub save_width: f32,
    pub save_height: f32,
    pub shortcut_height: f32,
    pub shortcut_label_height: f32,
    /// The side of a button, then the space between two of them
    pub icon: f32,
    pub icon_gap: f32,
    pub first_shortcut: i32,
    pub seen_shortcuts: i32,
    pub memory_y: f32,
    pub memory_height: f32,
    pub vram_y: f32,
}

/// The height of the bar under the memory.
const MEMORY_BAR: f32 = 3.0;

pub fn layout(content: &Content) -> Layout {
    let [screen_width, height] = content.screen;
    let mut out = Layout {
        padding: (height * 0.03).clamp(12.0, 32.0),
        width: (screen_width * 0.30).clamp(300.0, 440.0),
        title_height: content.title_font * 1.35,
        game_height: content.game_font * 1.30,
        hint_height: content.hint_font * (content.hint_lines as f32 * 1.15 + 0.2),
        memory_height: content.memory_font * 1.2,
        ..Layout::default()
    };
    let padding = out.padding;
    let game_height = if content.has_game {
        out.game_height
    } else {
        0.0
    };
    out.header_height = padding + out.title_height + game_height + padding * 0.55;
    out.footer_height = padding * 0.55 + out.hint_height + padding * 0.75;

    // The memory is just above the footer. It has its place before the rows, else the last one would be over it on
    // the small screens
    let memory_step = out.memory_height + MEMORY_BAR + (padding * 0.18).max(2.0);
    let memory_rows = i32::from(content.has_ram) + i32::from(content.has_vram);
    out.memory_y = height - out.footer_height - padding * 0.15 - memory_rows as f32 * memory_step;
    out.vram_y = out.memory_y + if content.has_ram { memory_step } else { 0.0 };

    out.rows_y = out.header_height + padding * 0.20;
    let bottom = if content.page == Page::Main {
        out.memory_y - padding * 0.60
    } else {
        height - out.footer_height - padding * 0.20
    };
    let available = (bottom - out.rows_y).max(1.0);
    let text_width = out.width - 2.0 * padding;
    if content.page == Page::Shortcuts {
        place_shortcuts(&mut out, content, available);
        return out;
    }

    out.row_height = (content.row_font * 2.2).min((available / content.rows as f32).max(1.0));
    out.text_height = (out.row_height * 0.6).min(content.row_font * 1.5);
    if content.page == Page::SaveStates {
        // A wider thumbnail would leave too little room for the date
        let height = (out.row_height * 0.70).min(58.0);
        let width = (height * 16.0 / 9.0).min(text_width * 0.34);
        out.thumb = [width, width * 9.0 / 16.0];
        let gap = (padding * 0.3).max(8.0);
        out.save_x = padding + width + gap;
        out.save_width = (text_width - width - gap).max(1.0);
        out.save_height = (out.row_height * 0.78).min(content.save_font * 2.2);
    }
    out
}

fn place_shortcuts(out: &mut Layout, content: &Content, available: f32) {
    let count = content.shortcuts.max(1);
    let smallest = (content.row_font * 1.20).max(26.0);
    out.seen_shortcuts = ((available / smallest) as i32).clamp(1, count);
    out.shortcut_height = (available / out.seen_shortcuts as f32).min(52.0);
    out.icon = (out.shortcut_height * 0.62).min(28.0);
    out.icon_gap = (out.icon * 0.28).max(5.0);
    out.shortcut_label_height = (out.shortcut_height * 0.7).min(content.shortcut_font * 1.4);
    let last = (content.shortcuts - out.seen_shortcuts).max(0);
    out.first_shortcut = content.first_shortcut.clamp(0, last);
}

/// A rectangle on the screen, in pixels.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Rect {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
}

/// The places of a label and of its value on one row.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct RowPlace {
    pub label: Rect,
    pub value: Rect,
}

/// The places of a save state row: its text and its thumbnail.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct SaveRowPlace {
    pub text: Rect,
    pub thumb_x: f32,
    pub thumb_y: f32,
    pub thumb_width: f32,
    pub thumb_height: f32,
}

pub fn header_title(layout: &Layout) -> Rect {
    Rect {
        x: layout.padding,
        y: layout.padding,
        width: layout.width - 2.0 * layout.padding,
        height: layout.title_height,
    }
}

pub fn header_game(layout: &Layout) -> Rect {
    Rect {
        x: layout.padding,
        y: layout.padding + layout.title_height,
        width: layout.width - 2.0 * layout.padding,
        height: layout.game_height,
    }
}

pub fn header_hint(layout: &Layout, screen_height: f32) -> Rect {
    Rect {
        x: layout.padding,
        y: screen_height - layout.padding - layout.hint_height,
        width: layout.width - 2.0 * layout.padding,
        height: layout.hint_height,
    }
}

pub fn empty_save(layout: &Layout) -> Rect {
    Rect {
        x: layout.padding,
        y: layout.rows_y + (layout.row_height - layout.text_height) * 0.5,
        width: layout.width - 2.0 * layout.padding,
        height: layout.text_height,
    }
}

pub fn main_row(layout: &Layout, at: i32, is_volume: bool, label_share: f32) -> RowPlace {
    let above = if is_volume {
        layout.row_height * 0.14
    } else {
        (layout.row_height - layout.text_height) * 0.5
    };
    let y = layout.rows_y + at as f32 * layout.row_height + above;
    let width = layout.width - 2.0 * layout.padding;
    let label_width = width * label_share;
    RowPlace {
        label: Rect {
            x: layout.padding,
            y,
            width: label_width,
            height: layout.text_height,
        },
        value: Rect {
            x: layout.padding + label_width,
            y,
            width: width * (1.0 - label_share),
            height: layout.text_height,
        },
    }
}

pub fn save_row(layout: &Layout, seen: i32) -> SaveRowPlace {
    let y = layout.rows_y + seen as f32 * layout.row_height;
    SaveRowPlace {
        text: Rect {
            x: layout.save_x,
            y: y + (layout.row_height - layout.save_height) * 0.5,
            width: layout.save_width,
            height: layout.save_height,
        },
        thumb_x: layout.padding,
        thumb_y: y + (layout.row_height - layout.thumb[1]) * 0.5,
        thumb_width: layout.thumb[0],
        thumb_height: layout.thumb[1],
    }
}

fn shortcut_start(layout: &Layout, buttons: usize) -> f32 {
    let mut x = layout.padding;
    for _ in 0..buttons {
        x += layout.icon + layout.icon_gap;
    }
    x += layout.icon_gap * 0.5;
    x
}

pub fn shortcut_button(layout: &Layout, seen: i32, button: usize) -> Rect {
    let mut x = layout.padding;
    for _ in 0..button {
        x += layout.icon + layout.icon_gap;
    }
    let y = layout.rows_y
        + seen as f32 * layout.shortcut_height
        + (layout.shortcut_height - layout.icon) * 0.5;
    Rect {
        x,
        y,
        width: layout.icon,
        height: layout.icon,
    }
}

pub fn shortcut_label(layout: &Layout, seen: i32, buttons: usize) -> Rect {
    let x = shortcut_start(layout, buttons);
    Rect {
        x,
        y: layout.rows_y
            + seen as f32 * layout.shortcut_height
            + (layout.shortcut_height - layout.shortcut_label_height) * 0.5,
        width: (layout.width - layout.padding - x).max(1.0),
        height: layout.shortcut_label_height,
    }
}

pub fn memory_row(layout: &Layout, y: f32) -> RowPlace {
    let width = layout.width - 2.0 * layout.padding;
    RowPlace {
        label: Rect {
            x: layout.padding,
            y,
            width: width * 0.25,
            height: layout.memory_height,
        },
        value: Rect {
            x: layout.padding + width * 0.25,
            y,
            width: width * 0.75,
            height: layout.memory_height,
        },
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const CONTENT: Content = Content {
        screen: [1920.0, 1080.0],
        title_font: 40.0,
        game_font: 30.0,
        hint_font: 20.0,
        row_font: 30.0,
        memory_font: 20.0,
        save_font: 20.0,
        shortcut_font: 20.0,
        hint_lines: 3,
        rows: 5,
        shortcuts: 30,
        first_shortcut: 100,
        page: Page::Main,
        has_game: true,
        has_ram: true,
        has_vram: true,
    };

    #[test]
    fn main_page() {
        let large = layout(&CONTENT);
        assert_eq!(large.width, 440.0);
        assert_eq!(large.row_height, 66.0);
        // On a small screen the last row stays above the memory
        let small = layout(&Content {
            screen: [640.0, 480.0],
            ..CONTENT
        });
        assert_eq!(small.width, 300.0);
        assert!(small.rows_y + 5.0 * small.row_height <= small.memory_y);
        assert!(small.vram_y > small.memory_y);
    }

    #[test]
    fn other_pages() {
        let saves = layout(&Content {
            page: Page::SaveStates,
            ..CONTENT
        });
        assert!(saves.thumb[0] > saves.thumb[1]);
        assert!(saves.save_x + saves.save_width <= saves.width);
        let shortcuts = layout(&Content {
            page: Page::Shortcuts,
            ..CONTENT
        });
        assert_eq!(shortcuts.first_shortcut, 30 - shortcuts.seen_shortcuts);
    }
    #[test]
    fn panel_places() {
        let layout = layout(&CONTENT);
        let title = header_title(&layout);
        assert_eq!(
            title,
            Rect {
                x: layout.padding,
                y: layout.padding,
                width: layout.width - 2.0 * layout.padding,
                height: layout.title_height
            }
        );
        let game = header_game(&layout);
        assert_eq!(game.y, layout.padding + layout.title_height);
        let hint = header_hint(&layout, 1080.0);
        assert_eq!(hint.y, 1080.0 - layout.padding - layout.hint_height);
        let empty = empty_save(&layout);
        assert_eq!(empty.height, layout.text_height);
        let row = main_row(&layout, 2, true, 0.6);
        let width = layout.width - 2.0 * layout.padding;
        assert_eq!(row.label.width, width * 0.6);
        assert_eq!(row.value.x, layout.padding + width * 0.6);
        assert!((row.value.width - width * 0.4).abs() < 1e-4);
        assert_eq!(
            row.label.y,
            layout.rows_y + 2.0 * layout.row_height + layout.row_height * 0.14
        );
        let save = save_row(&layout, 1);
        assert_eq!(save.text.x, layout.save_x);
        assert_eq!(save.thumb_width, layout.thumb[0]);
        assert_eq!(save.thumb_height, layout.thumb[1]);
        let button = shortcut_button(&layout, 0, 2);
        assert!((button.x - (layout.padding + 2.0 * (layout.icon + layout.icon_gap))).abs() < 1e-4);
        let label = shortcut_label(&layout, 0, 2);
        assert!(
            (label.x
                - (layout.padding + 2.0 * (layout.icon + layout.icon_gap) + layout.icon_gap * 0.5))
                .abs()
                < 1e-4
        );
        assert!((label.width - (layout.width - layout.padding - label.x).max(1.0)).abs() < 1e-4);

        let memory = memory_row(&layout, layout.memory_y);
        assert_eq!(memory.label.width, width * 0.25);
        assert_eq!(memory.value.width, width * 0.75);
    }
}
