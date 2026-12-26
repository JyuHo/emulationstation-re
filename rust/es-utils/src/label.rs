//! A text of a theme or a menu: how it moves when it is too long, where it is in its rectangle, and its reflection (see
//! [`text_box`](crate::text_box)).

use crate::component::{Area, Pair};
use crate::component_state::State;
use crate::geometry::{Rect, Transform};
use crate::image_layout::{fade_text, picture_opacity, reflection};
use crate::text_box::{whole_lines, Around, Lines, Moving};
use crate::widget::{is_out, Canvas, Property, Widget};
use std::any::Any;

/// How a text that is too long moves.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(u8)]
pub enum Scroll {
    None,
    /// On one line.
    Sideways,
    Down,
}

/// What is asked for the text. C++ also reads and changes it.
#[derive(Clone)]
#[repr(C)]
pub struct Options {
    pub glow_offset: Pair,
    /// How far the reflection is seen, at its top and at its bottom.
    pub reflection: Pair,
    pub color: u32,
    pub background: u32,
    pub glow_color: u32,
    pub glow_size: u32,
    /// The time before it moves, then the one for a pixel, in milliseconds.
    pub delay: i32,
    pub speed: i32,
    pub line_spacing: f32,
    pub letter_spacing: f32,
    /// -1 for the start, 0 for the middle and 1 for the end.
    pub horizontal: i8,
    pub vertical: i8,
    pub scroll: Scroll,
    pub lines: Lines,
    pub has_background: bool,
    pub is_uppercase: bool,
    /// Whether the reflection starts at the end of the component, not of the text.
    pub reflects_on_frame: bool,
    /// An element that a theme has added.
    pub is_extra: bool,
}

/// The font of the text.
pub trait Font {
    /// The width of its letters.
    fn letters(&self) -> f32;
    /// The width of the text, or its height once it is cut in lines.
    fn length(&self, has_lines: bool) -> f32;
}

pub struct Label {
    pub options: Options,
    moving: Moving,
    /// None until it is needed.
    length: Option<i32>,
    is_clipping: bool,
    has_area: bool,
}

const FIRST_DELAY: i32 = 6000;
const TIME_FOR_PIXEL: i32 = 150;
/// The time before a line goes around.
const LINE_DELAY: f32 = 1000.0;

impl Label {
    pub fn new() -> Self {
        Self {
            options: Options {
                glow_offset: [0.0; 2],
                reflection: [0.0; 2],
                color: 0xFF,
                background: 0,
                glow_color: 0,
                glow_size: 2,
                delay: FIRST_DELAY,
                speed: TIME_FOR_PIXEL,
                line_spacing: 1.5,
                letter_spacing: 0.0,
                horizontal: -1,
                vertical: 0,
                scroll: Scroll::None,
                lines: Lines::Auto,
                has_background: false,
                is_uppercase: false,
                reflects_on_frame: false,
                is_extra: false,
            },
            moving: Moving::default(),
            length: None,
            is_clipping: false,
            has_area: false,
        }
    }

    /// The text, its font or its place has changed.
    pub fn forget_length(&mut self) {
        self.length = None;
    }

    /// Waits again before it moves.
    pub fn wait(&mut self, has_text: bool) {
        self.moving.time = if self.options.scroll != Scroll::None && has_text {
            Moving::start(self.options.delay, self.options.speed).time
        } else {
            0
        };
    }

    /// Goes back to its start.
    pub fn restart(&mut self, has_text: bool) {
        self.moving = Moving::default();
        self.wait(has_text);
    }

    pub fn go_on(&mut self, state: &State, elapsed: i32, font: &dyn Font) {
        if !state.is_showing {
            self.moving = Moving::default();
            return;
        }
        let [width, height] = state.place.size;
        let [left, top, right, _] = state.place.padding;
        let mut length = |has_lines| {
            *self
                .length
                .get_or_insert_with(|| font.length(has_lines) as i32)
        };
        match self.options.scroll {
            Scroll::Down if height > 0.0 => {
                // The padding at the top counts twice, as in the first versions
                let room = (height - top - top) as i32;
                let (delay, speed) = (self.options.delay, self.options.speed);
                let length = length(true);
                self.moving.go_down(elapsed, length, room, delay, speed);
            }
            Scroll::Sideways if width > 0.0 && self.options.lines != Lines::Several => {
                let line = Around {
                    length: length(false) as f32,
                    room: width - left - right,
                    letters: font.letters(),
                    delay: LINE_DELAY,
                };
                self.moving.go_around(elapsed, &line);
            }
            _ => self.moving = Moving::default(),
        }
    }

    /// Where the text starts in its rectangle.
    fn start(&self, state: &State, text: Pair) -> Pair {
        let (height, [left, top, _, bottom]) = (state.place.size[1], state.place.padding);
        let from_top = match self.options.vertical {
            0 => (height - text[1]) / 2.0,
            1 => height - text[1] - bottom,
            _ => 0.0,
        };
        [left, top + from_top]
    }

    /// Keeps the text in its rectangle. Gives the height of the rectangle for a text that goes down.
    fn clip(
        &mut self,
        state: &State,
        place: &Transform,
        line: f32,
        canvas: &mut dyn Canvas,
    ) -> Option<i32> {
        if state.place.rotation != 0.0 || place.0[1] != 0.0 {
            return None;
        }
        let options = &self.options;
        let [width, height] = state.place.size;
        let mut area = Rect::of_component(place, width, height);
        if options.scroll == Scroll::None {
            if !options.is_extra {
                return None;
            }
            if options.vertical == -1 && options.lines == Lines::Several {
                area.height = whole_lines(area.height, line);
            }
        }
        canvas.push_area(area);
        self.has_area = true;
        (options.scroll == Scroll::Down).then_some(area.height)
    }

    fn draw(
        &self,
        state: &State,
        place: &Transform,
        text: Pair,
        high: Option<i32>,
        canvas: &mut dyn Canvas,
    ) {
        let options = &self.options;
        let [width, height] = state.place.size;
        let start = self.start(state, text);
        canvas.outline(place, [0.0, 0.0, width, height], false);

        let moved = |x: i32, y: i32| {
            let mut moved = *place;
            moved.translate([start[0] - x as f32, start[1] - y as f32, 0.0]);
            moved
        };
        let is_down = options.scroll == Scroll::Down;
        let offset = self.moving.offset;
        let mut last = if is_down {
            moved(0, offset)
        } else {
            moved(offset, 0)
        };
        let left = match options.horizontal {
            0 => (width - text[0]) / 2.0,
            1 => width - text[0],
            _ => 0.0,
        };
        canvas.outline(&last, [left, 0.0, text[0], text[1]], true);
        canvas.text(&last, high.map(|high| [offset, high]));

        // The copy that follows a line
        if self.moving.second != 0 && !is_down {
            last = moved(self.moving.second, 0);
            canvas.text(&last, None);
        }

        if options.reflection != [0.0; 2] {
            let opacity = picture_opacity(state.seen_opacity(), 255);
            let colors = reflection(options.color, opacity, options.reflection);
            last.translate([-start[0], -start[1], 0.0]);
            last.0[5] = -last.0[5];
            let frame = if options.reflects_on_frame {
                height
            } else {
                text[1]
            };
            last.0[13] = last.0[13] + start[1] + text[1] + frame;
            canvas.set_matrix(&last);
            canvas.text_reflection(colors);
        }
    }
}

impl Default for Label {
    fn default() -> Self {
        Self::new()
    }
}

impl Widget for Label {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        if self.options.color & 0xFF == 0 || is_out(state, place, canvas) {
            return false;
        }
        let background = self.options.background;
        if self.options.has_background && background != 0 {
            let [width, height] = state.place.size;
            let area: Area = [0.0, 0.0, width, height];
            canvas.set_matrix(place);
            canvas.rect(area, fade_text(background, state.seen_opacity()));
        }
        let Some([width, height, line]) = canvas.text_size() else {
            return true;
        };
        let high = self.clip(state, place, line, canvas);
        canvas.clip(true);
        self.is_clipping = true;
        self.draw(state, place, [width, height], high, canvas);
        true
    }

    fn render_over(&mut self, _state: &State, _place: &Transform, canvas: &mut dyn Canvas) {
        if std::mem::take(&mut self.is_clipping) {
            canvas.clip(false);
        }
        if std::mem::take(&mut self.has_area) {
            canvas.pop_area();
        }
    }

    fn property(&self, name: &[u8]) -> Option<Property<'_>> {
        let options = &self.options;
        let text = |text: &'static str| Property::Text(text.as_bytes().into());
        Some(match name {
            b"color" => Property::Color(options.color),
            b"backgroundColor" => Property::Color(options.background),
            b"glowColor" => Property::Color(options.glow_color),
            b"glowSize" => Property::Color(options.glow_size),
            b"glowOffset" => Property::Pair(options.glow_offset),
            b"reflexion" => Property::Pair(options.reflection),
            b"lineSpacing" => Property::Number(options.line_spacing),
            b"autoScroll" => text(match options.scroll {
                Scroll::None => "",
                Scroll::Sideways => "horizontal",
                Scroll::Down => "vertical",
            }),
            b"autoScrollDelay" => Property::Color(options.delay as u32),
            b"autoScrollSpeed" => Property::Color(options.speed as u32),
            b"singleLineScroll" => Property::Bool(options.scroll == Scroll::Sideways),
            b"multiLine" => text(match options.lines {
                Lines::Auto => "",
                Lines::Several => "true",
                Lines::One => "false",
            }),
            _ => return None,
        })
    }

    /// Without those that change the size of the text: C++ has its font.
    fn set_property(&mut self, name: &[u8], value: &Property) -> bool {
        let options = &mut self.options;
        match (name, value) {
            (b"backgroundColor", Property::Color(color)) => {
                options.background = *color;
                options.has_background = *color != 0;
            }
            (b"glowColor", Property::Color(color)) => options.glow_color = *color,
            (b"glowSize", Property::Number(size)) => options.glow_size = *size as i32 as u32,
            (b"glowOffset", Property::Pair(offset)) => options.glow_offset = *offset,
            (b"reflexion", Property::Pair(parts)) => options.reflection = *parts,
            (b"autoScrollDelay", Property::Color(delay)) => options.delay = *delay as i32,
            (b"autoScrollSpeed", Property::Color(speed)) => options.speed = *speed as i32,
            _ => return false,
        }
        true
    }

    fn set_from_theme(&mut self, name: &[u8], value: &Property) {
        const LONGEST: f32 = 1_000_000.0;
        let options = &mut self.options;
        match (name, value) {
            (b"reflexionOnFrame", Property::Bool(is_on)) => options.reflects_on_frame = *is_on,
            (b"autoScrollDelay", Property::Number(delay)) => {
                options.delay = delay.clamp(0.0, LONGEST) as i32;
            }
            (b"autoScrollSpeed", Property::Number(speed)) => {
                options.speed = speed.clamp(10.0, LONGEST) as i32;
            }
            _ => {
                self.set_property(name, value);
            }
        }
        if name == b"backgroundColor" {
            self.options.has_background = true;
        }
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    struct Letters;

    impl Font for Letters {
        fn letters(&self) -> f32 {
            400.0
        }
        fn length(&self, has_lines: bool) -> f32 {
            if has_lines {
                60.0
            } else {
                300.0
            }
        }
    }

    fn shown(size: Pair) -> State {
        let mut state = State {
            is_showing: true,
            ..State::default()
        };
        state.place.size = size;
        state
    }

    #[test]
    fn long_texts_move() {
        let mut state = shown([100.0, 20.0]);
        let mut label = Label::new();
        label.go_on(&state, 3000, &Letters);
        assert_eq!(label.moving, Moving::default());

        label.options.scroll = Scroll::Sideways;
        label.go_on(&state, 2000, &Letters);
        assert!(label.moving.offset > 0);
        state.is_showing = false;
        label.go_on(&state, 2000, &Letters);
        assert_eq!(label.moving, Moving::default());
    }

    #[test]
    fn place_in_the_rectangle() {
        let mut state = shown([100.0, 50.0]);
        state.place.padding = [1.0, 2.0, 3.0, 4.0];
        let mut label = Label::new();
        assert_eq!(label.start(&state, [10.0, 20.0]), [1.0, 17.0]);
        label.options.vertical = 1;
        assert_eq!(label.start(&state, [10.0, 20.0]), [1.0, 28.0]);
        label.options.vertical = -1;
        assert_eq!(label.start(&state, [10.0, 20.0]), [1.0, 2.0]);
    }
}
