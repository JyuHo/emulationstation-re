//! What is drawn around the rows of a menu or its tabs: C++ draws their components between these parts.

use crate::component::{Area, Pair};
use crate::component_state::State;
use crate::geometry::{round, Rect, Transform};
use crate::menu_strip::Strip;
use crate::widget::{Blend, Canvas, Widget};
use std::any::Any;

/// How much the row under the mouse is seen.
pub(crate) const POINTED: f32 = 0.1;
/// The line under the selected tab without the focus, for the width of the screen.
const TAB_LINE: f32 = 0.0025;

/// Less visible: the opacity of the menu, and a part of it.
pub(crate) fn faded(color: u32, opacity: f32, part: f32) -> u32 {
    (color & 0xFFFF_FF00) | u32::from(((color & 0xFF) as f32 * opacity * part) as u8)
}

pub(crate) fn opacity(state: &State) -> f32 {
    f32::from(state.seen_opacity()) / 255.0
}

/// Keeps what follows in the strip.
fn cut(place: &Transform, size: Pair, canvas: &mut dyn Canvas) {
    let [x, y] = [place.0[12], place.0[13]];
    let end = place.apply([size[0], size[1], 0.0]);
    canvas.push_area(Rect::new(
        x as i32,
        y as i32,
        round(end[0] - x),
        round(end[1] - y + 1.0),
    ));
}

impl Strip {
    fn has_selector(&self) -> bool {
        self.style.selector != self.style.background && self.style.selector & 0xFF != 0
    }

    /// Behind the texts of the rows.
    fn draw_bars(&self, state: &State, place: &Transform, canvas: &mut dyn Canvas) {
        let size = state.place.size;
        let mut draw = |area: Area, part: f32| {
            let colors = [self.style.selector, self.style.selector_end]
                .map(|color| faded(color, opacity(state), part));
            canvas.set_matrix(place);
            canvas.gradient(area, colors, self.style.is_horizontal, Blend::Normal);
        };
        if self.is_read_only {
            return;
        }
        let seen = self.seen(size);
        let mut start = self.start(seen.start);
        for row in seen {
            let is_selected = self.is_focused && self.cursor() == Some(row);
            if is_selected && self.rows[row].is_selectable && self.has_selector() {
                draw(self.area(row, self.selector, size), 1.0);
            }
            if self.hot == Some(row) {
                draw(self.area(row, start, size), POINTED);
            }
            start += self.rows[row].length;
        }
    }

    fn draw_row_lines(&self, state: &State, place: &Transform, canvas: &mut dyn Canvas) {
        let [line, group_line] = [self.style.separator, self.style.group_separator];
        if line == 0 && group_line == 0 {
            return;
        }
        canvas.set_matrix(place);
        let size = state.place.size;
        let mut draw = |y: f32, color: u32| {
            canvas.rect([0.0, y, size[0], 1.0], faded(color, opacity(state), 1.0));
        };
        let seen = self.seen(size);
        let mut start = self.start(seen.start);
        for row in seen {
            let is_after_group = row > 0 && self.rows[row - 1].is_group;
            if is_after_group && group_line != line {
                draw(start - 2.0, group_line);
            } else if line != 0 {
                draw(start, line);
            }
            start += self.rows[row].length;
        }
        draw(start, line);
    }

    /// Over the tabs that are not selected, and behind the text of the selected one.
    pub fn draw_tab_selector(&self, state: &State, place: &Transform, canvas: &mut dyn Canvas) {
        canvas.set_matrix(place);
        let Some(cursor) = self.cursor().filter(|_| self.has_selector()) else {
            return;
        };
        let mut area = self.area(cursor, self.selector, state.place.size);
        if !self.is_focused {
            let line = canvas.screen()[0] * TAB_LINE;
            area[1] = area[3] - line;
            area[3] = line;
        }
        let Self { style, .. } = self;
        canvas.gradient(area, [style.background; 2], true, Blend::Erase);
        canvas.gradient(area, [style.selector; 2], style.is_horizontal, Blend::Add);
    }

    fn draw_tab_lines(&self, state: &State, place: &Transform, canvas: &mut dyn Canvas) {
        canvas.set_matrix(place);
        let mut draw = |x: f32| {
            let height = state.place.size[1];
            canvas.rect([x, 0.0, 1.0, height], self.style.separator);
        };
        let mut start = 0.0;
        for row in &self.rows {
            draw(start);
            start += row.length;
        }
        draw(start);
    }
}

impl Widget for Strip {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        if self.rows.is_empty() {
            return false;
        }
        cut(place, state.place.size, canvas);
        let by = -(round(self.camera) as f32);
        if self.is_tabs {
            place.translate([by, 0.0, 0.0]);
            if let Some(row) = self
                .hot
                .filter(|row| self.seen(state.place.size).contains(row))
            {
                canvas.set_matrix(place);
                canvas.rect(self.area(row, self.start(row), state.place.size), 0x10);
            }
        } else {
            place.translate([0.0, by, 0.0]);
            self.draw_bars(state, place, canvas);
        }
        true
    }

    fn render_over(&mut self, state: &State, place: &Transform, canvas: &mut dyn Canvas) {
        if self.is_tabs {
            self.draw_tab_lines(state, place, canvas);
        } else {
            self.draw_row_lines(state, place, canvas);
        }
        canvas.pop_area();
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn colors() {
        assert_eq!(faded(0x1122_3380, 0.5, 1.0), 0x1122_3340);
        assert_eq!(faded(0x1122_33FF, 1.0, POINTED), 0x1122_3319);
    }
}
