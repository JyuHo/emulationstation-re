//! The list of the games or of the systems, written as texts: its rows all have the same height.

use crate::component::{Area, Pair};
use crate::component_state::State;
use crate::geometry::{Rect, Transform};
use crate::list_scroll::{dragged, Rows};
use crate::menu_strip_drawing::{faded, opacity, POINTED};
use crate::text_box::{Around, Moving};
use crate::widget::{Blend, Canvas, Widget};
use std::any::Any;
use std::ops::Range;

/// How long the button of the mouse is kept to open the menu of a game, in milliseconds.
const KEPT: i32 = 1000;
/// Before a text that is too long moves.
const DELAY: f32 = 3000.0;
/// The rows that are prepared before the first one and after the last one, when the theme draws them.
const PREPARED: i32 = 2;

/// What the theme asks for.
#[derive(Clone, Debug, PartialEq)]
#[repr(C)]
pub struct Options {
    /// A row has one of them.
    pub colors: [u32; 2],
    /// 0: the same as the other rows.
    pub selected: u32,
    /// Of the end of the text, for its own color.
    pub extra: u32,
    pub extra_selected: u32,
    pub selector: u32,
    pub selector_end: u32,
    pub selector_height: f32,
    /// From the top of the row.
    pub selector_top: f32,
    pub margin: f32,
    pub line_spacing: f32,
    /// The height of the letters of the font.
    pub letters: f32,
    /// How many rows are seen, or none if it depends on the font.
    pub lines: i32,
    /// -1 for the left, 0 for the middle and 1 for the right.
    pub alignment: i8,
    pub has_extra: bool,
    pub has_extra_selected: bool,
    pub is_horizontal: bool,
    /// The theme says how to draw a row.
    pub has_templates: bool,
    /// Shows where the list is.
    pub is_pointed: bool,
}

impl Default for Options {
    fn default() -> Self {
        Self {
            colors: [0x0000_FFFF, 0x00FF_00FF],
            selected: 0,
            extra: 0,
            extra_selected: 0,
            selector: 0xFF,
            selector_end: 0xFF,
            selector_height: 0.0,
            selector_top: 0.0,
            margin: 0.0,
            line_spacing: 1.5,
            letters: 0.0,
            lines: -1,
            alignment: 0,
            has_extra: false,
            has_extra_selected: false,
            is_horizontal: true,
            has_templates: false,
            is_pointed: false,
        }
    }
}

/// How the text of a row is drawn.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct RowText {
    pub color: u32,
    /// Only with `has_extra`.
    pub extra: u32,
    pub place: Pair,
    /// Where it is drawn again, when its start follows its end.
    pub again: f32,
    pub has_extra: bool,
    pub is_repeated: bool,
}

/// The button of the mouse.
#[derive(Clone, Copy, Default)]
struct Press {
    /// The row that was already selected: a click starts it.
    row: Option<usize>,
    y: Option<i32>,
    /// How long it has been kept on a row.
    kept: Option<i32>,
}

#[derive(Default)]
pub struct TextList {
    pub options: Options,
    count: usize,
    cursor: Option<usize>,
    pub camera: f32,
    moving: Moving,
    /// The row under the mouse.
    hot: Option<usize>,
    press: Press,
}

impl TextList {
    pub fn set_rows(&mut self, count: usize, cursor: i32) {
        self.count = count;
        let cursor = usize::try_from(cursor).ok();
        self.cursor = cursor.filter(|cursor| *cursor < count);
    }

    pub fn row_height(&self, size: Pair) -> f32 {
        let Options {
            lines,
            letters,
            line_spacing,
            ..
        } = self.options;
        if lines > 0 {
            size[1] / lines as f32
        } else {
            letters * line_spacing
        }
    }

    fn rows(&self, size: Pair) -> Rows {
        Rows {
            count: self.count as i32,
            height: self.row_height(size),
            seen: size[1],
        }
    }

    /// The rows on the screen, and those that are prepared around them.
    pub fn seen(&self, size: Pair) -> Range<usize> {
        let more = if self.options.has_templates {
            PREPARED
        } else {
            0
        };
        let [first, end] = self
            .rows(size)
            .range(self.camera, self.options.lines, more)
            .map(|row| usize::try_from(row).unwrap_or(0));
        first..end
    }

    fn first_top(&self, first: usize, height: f32) -> f32 {
        first as f32 * height - self.camera
    }

    /// Where a row that is seen starts.
    pub fn top(&self, row: usize, size: Pair) -> f32 {
        let height = self.row_height(size);
        let first = self.seen(size).start;
        (first..row).fold(self.first_top(first, height), |top, _| top + height)
    }

    /// Puts the selected row in the middle.
    pub fn follow(&mut self, size: Pair) {
        let cursor = self.cursor.unwrap_or(self.count);
        self.camera = self.rows(size).camera(cursor as i32);
    }

    /// Once the cursor has moved, or the list is shown again.
    pub fn stop_text(&mut self) {
        self.moving = Moving::default();
    }

    /// Moves the text of the selected row when it is too long. `letters`: the width of the letters of the font.
    pub fn move_text(&mut self, elapsed: i32, length: f32, letters: f32, size: Pair) {
        let line = Around {
            length,
            room: size[0] - self.options.margin * 2.0,
            letters,
            delay: DELAY,
        };
        self.moving.go_around(elapsed, &line);
    }

    /// `text`: its size. `color`: the number of its color.
    pub fn text(&self, row: usize, text: Pair, color: usize, size: Pair) -> RowText {
        let options = &self.options;
        let is_selected = self.cursor == Some(row);
        let color = if is_selected && options.selected != 0 {
            options.selected
        } else {
            options.colors[color.min(1)]
        };
        let is_extra_selected = is_selected && options.has_extra_selected;

        let mut top = self.top(row, size);
        if options.lines > 0 {
            top += ((self.row_height(size) - text[1]) / 2.0) as i32 as f32;
        }
        let left = match options.alignment {
            0 => ((size[0] - text[0]) / 2.0) as i32 as f32,
            1 => size[0] - text[0] - options.margin,
            _ => options.margin,
        };
        let left = if left < options.margin {
            options.margin
        } else {
            left
        };
        let moved = |by: i32| left - by as f32;
        RowText {
            color,
            extra: if is_extra_selected {
                options.extra_selected
            } else {
                options.extra
            },
            place: [
                moved(if is_selected {
                    self.moving.offset.max(0)
                } else {
                    0
                }),
                top,
            ],
            again: moved(self.moving.second),
            has_extra: is_extra_selected || options.has_extra,
            is_repeated: is_selected && self.moving.second < 0,
        }
    }

    /// The bar behind the text of the selected row, or of the one under the mouse.
    pub fn draw_bar(&self, row: usize, state: &State, place: &Transform, canvas: &mut dyn Canvas) {
        let (options, size) = (&self.options, state.place.size);
        let (height, part) = if self.cursor == Some(row) {
            (options.selector_height, 1.0)
        } else if self.hot == Some(row) {
            (self.row_height(size), POINTED)
        } else {
            return;
        };
        let top = self.top(row, size) + options.selector_top;
        let colors = [options.selector, options.selector_end]
            .map(|color| faded(color, opacity(state), part));
        canvas.set_matrix(place);
        let area = [0.0, top, size[0], height];
        canvas.gradient(area, colors, options.is_horizontal, Blend::Normal);
    }

    /// Finds the row under the mouse: `is_under` tells whether it is in this area of the list.
    pub fn point(&mut self, size: Pair, mut is_under: impl FnMut(Area) -> bool) {
        let rows = self.rows(size);
        let first = (self.camera / rows.height) as usize;
        self.hot = (first.saturating_sub(1)..self.count)
            .map(|row| (row, row as f32 * rows.height - self.camera))
            .skip_while(|(_, top)| top + rows.height < 0.0)
            .take_while(|(row, top)| *row == 0 || *top <= size[1])
            .find(|(_, top)| is_under([0.0, *top, size[0], rows.height]))
            .map(|(row, _)| row);
    }

    pub fn leave(&mut self) {
        self.hot = None;
    }

    /// The button is pressed. Gives the row to select.
    pub fn press(&mut self, y: i32) -> Option<usize> {
        self.hot = self.hot.filter(|row| *row < self.count);
        self.press = Press {
            row: self.hot.filter(|_| self.hot == self.cursor),
            y: Some(y),
            kept: self.hot.map(|_| 0),
        };
        self.hot
    }

    /// True if this is a click on the row that was already selected.
    pub fn release(&mut self) -> bool {
        let row = std::mem::take(&mut self.press).row;
        row.is_some() && row == self.hot && row == self.cursor
    }

    /// The mouse moves with its button pressed.
    pub fn drag(&mut self, y: i32, size: Pair) {
        let Some(from) = self.press.y else {
            return;
        };
        self.press.kept = None;
        self.hot = None;
        let total = self.row_height(size) * self.count as f32;
        if let Some(camera) = dragged(self.camera, from - y, total, size[1]) {
            self.camera = camera;
            self.press.y = Some(y);
        }
    }

    /// The button is not kept any more on its row.
    pub fn stop_press(&mut self) {
        self.press.kept = None;
    }

    /// True when the button has been kept long enough.
    pub fn is_kept(&mut self, elapsed: i32) -> bool {
        let Some(kept) = &mut self.press.kept else {
            return false;
        };
        *kept += elapsed;
        if *kept < KEPT {
            return false;
        }
        self.press.kept = None;
        self.press.y = None;
        self.hot = None;
        true
    }
}

impl Widget for TextList {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let size = state.place.size;
        if self.count == 0 || !canvas.shows(place, size) {
            return false;
        }
        if self.options.is_pointed {
            canvas.set_matrix(place);
            canvas.rect([0.0, 0.0, size[0], size[1]], 0xFF00_0033);
        }
        canvas.push_area(Rect::of_component(place, size[0], size[1]));
        true
    }

    fn render_over(&mut self, _state: &State, _place: &Transform, canvas: &mut dyn Canvas) {
        canvas.pop_area();
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const SIZE: Pair = [200.0, 50.0];

    fn list(cursor: i32) -> TextList {
        let mut list = TextList::default();
        list.options.letters = 10.0;
        list.options.line_spacing = 2.0;
        list.set_rows(10, cursor);
        list.follow(SIZE);
        list
    }

    #[test]
    fn rows() {
        let mut list = list(5);
        assert_eq!(
            (list.camera, list.seen(SIZE), list.top(6, SIZE)),
            (85.0, 4..7, 35.0)
        );
        list.options.has_templates = true;
        assert_eq!((list.seen(SIZE), list.top(6, SIZE)), (2..9, 35.0));
        list.options.lines = 5;
        assert_eq!(list.row_height(SIZE), 10.0);
    }

    #[test]
    fn texts() {
        let mut list = list(0);
        list.options.margin = 5.0;
        list.options.selected = 0xFF;
        let text = |list: &TextList, row, length| list.text(row, [length, 10.0], 1, SIZE);
        assert_eq!(
            (text(&list, 0, 101.0).place, text(&list, 0, 101.0).color),
            ([49.0, 0.0], 0xFF)
        );
        assert_eq!(
            (text(&list, 1, 300.0).place, text(&list, 1, 300.0).color),
            ([5.0, 20.0], 0x00FF_00FF)
        );
        list.options.alignment = 1;
        assert_eq!(text(&list, 1, 100.0).place, [95.0, 20.0]);

        list.move_text(6000, 300.0, 100.0, SIZE);
        assert!(text(&list, 0, 300.0).place[0] < 5.0 && text(&list, 1, 300.0).place[0] == 5.0);
        list.stop_text();
        assert_eq!(text(&list, 0, 300.0).place[0], 5.0);
    }

    #[test]
    fn mouse() {
        let mut list = list(0);
        let under = |y: f32| move |area: Area| y >= area[1] && y < area[1] + area[3];
        list.point(SIZE, under(25.0));
        assert_eq!((list.press(25), list.release()), (Some(1), false));
        list.set_rows(10, 1);
        list.press(25);
        assert!(!list.is_kept(500) && list.release());
        list.press(25);
        assert!(!list.is_kept(500) && list.is_kept(500) && !list.is_kept(5000));
        list.drag(0, SIZE);
        assert_eq!((list.camera, list.release()), (0.0, false));

        list.press(25);
        list.drag(5, SIZE);
        assert_eq!((list.camera, list.hot), (20.0, None));
        list.point(SIZE, under(45.0));
        assert_eq!(list.hot, Some(3));
        list.set_rows(2, 1);
        assert_eq!(list.press(0), None);
    }
}
