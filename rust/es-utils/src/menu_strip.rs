//! The rows of a menu, one under another, or its tabs, one beside another: which one is selected, which ones are seen
//! and how far they have moved. What is drawn is in [`menu_strip_drawing`](crate::menu_strip_drawing).

use crate::component::{Area, Pair};
use crate::list_scroll;
use crate::menu_row::{self, Row};
use std::ops::Range;

/// The colors of the theme of the menus.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Style {
    pub selector: u32,
    pub selector_end: u32,
    /// What is behind the menu.
    pub background: u32,
    pub separator: u32,
    pub group_separator: u32,
    pub is_horizontal: bool,
}

/// How the texts of a row are written.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(u8)]
pub enum RowLook {
    Normal,
    Selected,
    Group,
    /// Under the mouse, when this is asked in the settings.
    Pointed,
}

/// The button of the mouse that is kept.
#[derive(Clone, Copy)]
struct Press {
    row: Option<usize>,
    y: i32,
    is_dragged: bool,
}

#[derive(Default)]
pub struct Strip {
    pub(crate) is_tabs: bool,
    pub(crate) rows: Vec<Row>,
    cursor: i32,
    pub style: Style,
    pub is_focused: bool,
    /// Nothing can be selected.
    pub is_read_only: bool,
    /// The one under the mouse.
    pub(crate) hot: Option<usize>,
    /// Where the selected one was when it was selected.
    pub(crate) selector: f32,
    pub camera: f32,
    press: Option<Press>,
}

impl Strip {
    pub fn new(is_tabs: bool) -> Self {
        Self {
            is_tabs,
            ..Self::default()
        }
    }

    /// They can change at any time, as their components do.
    pub fn set_rows(&mut self, rows: &[Row], cursor: i32) {
        self.rows.clear();
        self.rows.extend(rows);
        self.cursor = cursor;
        self.hot = self.hot.filter(|row| *row < rows.len());
    }

    pub(crate) fn cursor(&self) -> Option<usize> {
        let cursor = usize::try_from(self.cursor).ok();
        cursor.filter(|cursor| *cursor < self.rows.len())
    }

    /// The length of the strip in this size.
    pub(crate) fn seen_length(&self, size: Pair) -> f32 {
        size[usize::from(!self.is_tabs)]
    }

    /// Where a row starts.
    pub(crate) fn start(&self, row: usize) -> f32 {
        let before = self.rows.iter().take(row);
        before.fold(0.0, |start, row| start + row.length)
    }

    pub fn total(&self) -> f32 {
        self.start(self.rows.len())
    }

    pub(crate) fn area(&self, row: usize, start: f32, size: Pair) -> Area {
        let length = self.rows[row].length;
        if self.is_tabs {
            [start, 0.0, length, size[1]]
        } else {
            [0.0, start, size[0], length]
        }
    }

    /// The rows on the screen. The tabs that are before them are there too.
    pub fn seen(&self, size: Pair) -> Range<usize> {
        let length = self.seen_length(size);
        let mut first = None;
        let mut start = 0.0;
        for (i, row) in self.rows.iter().enumerate() {
            if self.is_tabs || start - self.camera + row.length >= 0.0 {
                first = first.or(Some(i));
            }
            start += row.length;
            if start - self.camera > length {
                return first.unwrap_or(i + 1)..i + 1;
            }
        }
        first.unwrap_or(self.rows.len())..self.rows.len()
    }

    /// Once the cursor has moved.
    pub fn select(&mut self, size: Pair) {
        self.selector = self.start(usize::try_from(self.cursor).unwrap_or(0));
        self.follow(size);
    }

    /// Moves the rows to show the selected one.
    pub fn follow(&mut self, size: Pair) {
        let seen = self.seen_length(size);
        self.camera = match self.cursor() {
            None => 0.0,
            Some(cursor) if self.is_tabs => {
                let end = (self.selector + self.rows[cursor].length) as i32 as f32;
                if end > seen {
                    end - seen
                } else {
                    0.0
                }
            }
            Some(cursor) => {
                let heights: Vec<_> = self.rows.iter().map(|row| row.length).collect();
                list_scroll::camera(&heights, cursor, self.selector, seen)
            }
        };
    }

    /// The first row from `cursor` that can be selected, or the one that is.
    pub fn selectable(&self, cursor: i32, by: i32) -> i32 {
        menu_row::selectable(&self.rows, cursor, by, self.cursor)
    }

    /// The row to select when the wheel turns. None if it stays the same.
    pub fn wheel(&self, by: i32) -> Option<usize> {
        let last = i32::try_from(self.rows.len()).ok()? - 1;
        let mut cursor = (self.cursor - by).max(0).min(last);
        loop {
            let row = usize::try_from(cursor).ok()?;
            if self.rows.get(row)?.is_selectable {
                return (cursor != self.cursor).then_some(row);
            }
            cursor += if by > 0 { -1 } else { 1 };
        }
    }

    /// Finds the row under the mouse: `is_under` tells whether it is in this area of the strip.
    pub fn point(&mut self, size: Pair, mut is_under: impl FnMut(Area) -> bool) {
        let seen = self.seen(size);
        let mut start = self.start(seen.start);
        self.hot = None;
        for row in seen {
            let Row {
                length,
                is_selectable,
                ..
            } = self.rows[row];
            let place = start - self.camera;
            if is_selectable && place + length >= 0.0 && is_under(self.area(row, place, size)) {
                self.hot = Some(row);
                break;
            }
            start += length;
        }
    }

    pub fn leave(&mut self) {
        self.hot = None;
    }

    /// The button is pressed. Gives the row to select.
    pub fn press(&mut self, y: i32) -> Option<usize> {
        self.press = Some(Press {
            row: self.hot,
            y,
            is_dragged: false,
        });
        self.hot
    }

    /// True if this is a click on the selected row.
    pub fn release(&mut self) -> bool {
        self.press.take().is_some_and(|press| {
            !press.is_dragged
                && press.row.is_some()
                && press.row == self.hot
                && press.row == self.cursor()
        })
    }

    /// The mouse moves with its button pressed.
    pub fn drag(&mut self, y: i32, size: Pair) {
        let (total, seen) = (self.total(), self.seen_length(size));
        let Some(press) = &mut self.press else {
            return;
        };
        press.is_dragged = true;
        self.hot = None;
        if let Some(camera) = list_scroll::dragged(self.camera, press.y - y, total, seen) {
            self.camera = camera;
            press.y = y;
        }
    }

    pub fn look(&self, row: usize, shows_mouse: bool) -> RowLook {
        let Some(Row {
            is_selectable,
            is_group,
            ..
        }) = self.rows.get(row)
        else {
            return RowLook::Normal;
        };
        let can_change = !self.is_read_only;
        if can_change && shows_mouse && self.hot == Some(row) {
            RowLook::Pointed
        } else if *is_group {
            RowLook::Group
        } else if can_change && *is_selectable && self.is_focused && self.cursor() == Some(row) {
            RowLook::Selected
        } else {
            RowLook::Normal
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const SIZE: Pair = [200.0, 50.0];

    fn strip(is_tabs: bool, cursor: i32) -> Strip {
        let mut strip = Strip::new(is_tabs);
        let rows = [true, false, false, false, true, false].map(|is_group| Row {
            length: 20.0,
            is_selectable: !is_group,
            is_group,
        });
        strip.set_rows(&rows, cursor);
        strip.select(SIZE);
        strip
    }

    #[test]
    fn follows_the_cursor() {
        assert_eq!(
            (strip(false, 1).camera, strip(false, 1).seen(SIZE)),
            (20.0, 0..4)
        );
        assert_eq!(
            (strip(false, 5).camera, strip(false, 5).seen(SIZE)),
            (70.0, 3..6)
        );
        let tabs = strip(true, 5);
        assert_eq!((tabs.camera, tabs.seen([50.0, 9.0])), (0.0, 0..3));
        assert_eq!(
            (strip(false, 9).camera, Strip::new(false).seen(SIZE)),
            (0.0, 0..0)
        );
    }

    #[test]
    fn wheel() {
        let strip = strip(false, 3);
        assert_eq!(
            (strip.wheel(-1), strip.wheel(1), strip.wheel(9)),
            (Some(5), Some(2), None)
        );
        assert_eq!((strip.wheel(0), strip.selectable(4, 1)), (None, 5));
    }

    #[test]
    fn mouse() {
        let mut strip = strip(false, 1);
        let under = |y: f32| move |area: Area| y >= area[1] && y < area[1] + area[3];
        strip.point(SIZE, under(25.0));
        assert_eq!(strip.press(25), Some(2));
        assert!(!strip.release());
        strip.set_rows(&strip.rows.clone(), 2);
        strip.press(25);
        assert!(strip.release() && !strip.release());

        strip.press(25);
        strip.drag(15, SIZE);
        assert_eq!(
            (strip.camera, strip.hot, strip.release()),
            (30.0, None, false)
        );
        strip.drag(0, SIZE);
        assert_eq!(strip.camera, 30.0);
        strip.point(SIZE, |area| area[1] > 45.0);
        assert_eq!(strip.hot, None);
        strip.hot = Some(5);
        let rows = strip.rows.clone();
        strip.set_rows(&rows[..5], 1);
        assert_eq!(strip.press(0), None);
    }

    #[test]
    fn looks() {
        let mut strip = strip(false, 1);
        strip.is_focused = true;
        strip.hot = Some(0);
        let looks = |strip: &Strip| {
            [
                strip.look(0, true),
                strip.look(0, false),
                strip.look(1, true),
                strip.look(9, true),
            ]
        };
        assert_eq!(
            looks(&strip),
            [
                RowLook::Pointed,
                RowLook::Group,
                RowLook::Selected,
                RowLook::Normal
            ]
        );
        strip.is_read_only = true;
        assert_eq!(
            looks(&strip),
            [
                RowLook::Group,
                RowLook::Group,
                RowLook::Normal,
                RowLook::Normal
            ]
        );
    }
}
