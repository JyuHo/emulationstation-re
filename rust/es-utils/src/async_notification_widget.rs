//! The box of a download or a scrape: a frame, three lines of text and a progress bar.

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::Transform;
use crate::image_layout::fade_text;
use crate::parts::Border;
use crate::shown::Library;
use crate::text_drawing::Alignment;
use crate::text_line::TextLine;
use crate::widget::{Canvas, Widget};
use crate::written::Pen;
use std::any::Any;
use std::rc::Rc;

const LINE: f32 = 1.5;
const FRAME_MARGIN: f32 = -32.0;

/// What the theme gives to the box.
pub struct Look {
    pub background_path: Vec<u8>,
    pub edge_color: u32,
    pub center_color: u32,
    pub corner: Pair,
    pub title_color: u32,
    pub text_color: u32,
}

pub struct AsyncNotificationWidget {
    background: Border,
    title: TextLine,
    game: TextLine,
    action: Option<TextLine>,
    width: f32,
    grid: Pair,
    row_height: f32,
    rows: usize,
    full: Pair,
    text_color: u32,
    percent: i32,
}

impl AsyncNotificationWidget {
    pub fn new(library: Rc<dyn Library>, font: Pen, look: &Look, has_action: bool) -> Self {
        let screen = library.screen();
        let padding = screen[0] * 0.01;
        let width = font.size(b"TEXT FOR SIZE CALCULATION TEST")[0];
        let line = font.line(LINE);

        let mut grid_height = line + line;
        let mut full_height = 2.0 * padding + line;
        full_height += line;
        if has_action {
            grid_height += line;
            full_height += line;
        }
        let full = [width + 2.0 * padding, full_height];
        let grid = [(full[0] - width) / 2.0, (full[1] - grid_height) / 2.0];
        let rows = if has_action { 3 } else { 2 };
        let row_height = grid_height / rows as f32;

        let mut background = Border::new(Rc::clone(&library), look.corner);
        background.configure(
            &look.background_path,
            look.edge_color,
            look.center_color,
            false,
        );
        background.fit_inside(full, [0.0; 2], [FRAME_MARGIN; 2]);

        let mut title = TextLine::new(font.clone(), look.title_color, Alignment::Left);
        title.set_box(width, row_height);
        let mut game = TextLine::new(font.clone(), look.text_color, Alignment::Left);
        game.set_box(width, row_height);
        let action = has_action.then(|| {
            let mut action = TextLine::new(font, look.text_color, Alignment::Left);
            action.set_box(width, row_height);
            action
        });

        Self {
            background,
            title,
            game,
            action,
            width,
            grid,
            row_height,
            rows,
            full,
            text_color: look.text_color,
            percent: -1,
        }
    }

    pub fn size(&self) -> Pair {
        self.full
    }

    /// The texts shown. The action is ignored when the box has no action line.
    pub fn set_texts(&mut self, title: &[u8], text: &[u8], action_text: &[u8]) {
        self.game.set_text(text);
        if let Some(action) = &mut self.action {
            action.set_text(action_text);
        }
        self.title.set_text(title);
    }

    pub fn set_percent(&mut self, percent: i32) {
        self.percent = percent;
    }

    fn last_position(&self) -> f32 {
        let mut sum = 0.0;
        for _ in 1..self.rows {
            sum += self.row_height;
        }
        sum
    }
}

impl Widget for AsyncNotificationWidget {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let opacity = state.seen_opacity();
        self.background.render(place, opacity, canvas);

        // The old component set the matrix of the component before the bar and the texts
        canvas.set_matrix(place);

        if self.percent >= 0 {
            let percent = ((f64::from(self.percent) / 100.0) as f32).clamp(0.0, 1.0);
            let last_y = self.last_position();
            let x = self.grid[0];
            let mut y = self.grid[1] + last_y;
            let w = self.width;
            let last_height = self.row_height;
            let h = last_height / 10.0;
            y += last_height;
            canvas.rect([x, y, w * percent, h], fade_text(self.text_color, opacity));
        }

        let mut grid_place = *place;
        grid_place.translate([self.grid[0], self.grid[1], 0.0]);
        let mut row_y = 0.0;
        {
            let mut line_place = grid_place;
            line_place.translate([0.0, row_y, 0.0]);
            self.title.draw(&line_place, opacity, canvas);
            row_y += self.row_height;
        }
        {
            let mut line_place = grid_place;
            line_place.translate([0.0, row_y, 0.0]);
            self.game.draw(&line_place, opacity, canvas);
            row_y += self.row_height;
        }
        if let Some(action) = &mut self.action {
            let mut line_place = grid_place;
            line_place.translate([0.0, row_y, 0.0]);
            action.draw(&line_place, opacity, canvas);
        }
        true
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::shown::fake::library;
    use crate::written::fake::Squares;

    fn look() -> Look {
        Look {
            background_path: b":/frame.png".to_vec(),
            edge_color: 0xFFFF_FFFF,
            center_color: 0xCCCC_CCFF,
            corner: [16.0; 2],
            title_color: 0xAAAA_AAFF,
            text_color: 0xFFFF_FFFF,
        }
    }

    #[test]
    fn has_the_size_of_the_old_box_with_two_or_three_lines() {
        let font: Pen = Rc::new(Squares(10.0));
        let width = "TEXT FOR SIZE CALCULATION TEST".len() as f32 * 10.0;
        let padding = 1280.0 * 0.01;
        let line = 15.0;
        let widget = AsyncNotificationWidget::new(library(), font.clone(), &look(), false);
        assert_eq!(
            widget.size(),
            [width + 2.0 * padding, 2.0 * padding + line + line]
        );
        assert_eq!(widget.row_height, line);
        let widget = AsyncNotificationWidget::new(library(), font, &look(), true);
        assert_eq!(
            widget.size(),
            [width + 2.0 * padding, 2.0 * padding + line + line + line]
        );
        assert_eq!(widget.row_height, line);
    }

    #[test]
    fn keeps_the_texts_and_the_percent() {
        let font: Pen = Rc::new(Squares(10.0));
        let mut widget = AsyncNotificationWidget::new(library(), font, &look(), true);
        widget.set_texts(b"SCRAPING", b"Game", b"50%");
        assert_eq!(widget.title.text(), b"SCRAPING");
        assert_eq!(widget.game.text(), b"Game");
        assert_eq!(widget.action.as_ref().unwrap().text(), b"50%");
        widget.set_percent(42);
        assert_eq!(widget.percent, 42);
        let mut without =
            AsyncNotificationWidget::new(library(), Rc::new(Squares(10.0)), &look(), false);
        without.set_texts(b"T", b"G", b"A");
        assert!(without.action.is_none());
    }
}
