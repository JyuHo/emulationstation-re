//! A text in its rectangle: on one line or more, cut or moving when it is too long.

use crate::unicode::next_cursor;

/// How a text uses its lines.
#[derive(Clone, Copy, PartialEq)]
#[repr(u8)]
pub enum Lines {
    /// As many as its height has room for.
    Auto,
    Several,
    One,
}

/// Whether the text can have several lines. `inside` is the height without the padding, and `line` the one of a line.
pub fn has_lines(lines: Lines, moves_sideways: bool, height: f32, inside: i32, line: f32) -> bool {
    match lines {
        Lines::Several => true,
        Lines::One => false,
        Lines::Auto => !moves_sideways && (height == 0.0 || inside as f32 > line * 1.8),
    }
}

/// The line that is shown of a text.
#[derive(Debug, PartialEq)]
pub struct Line {
    pub text: Vec<u8>,
    /// Whether it is larger than its place.
    pub is_long: bool,
}

/// The first line of a text. If it `is_cut`, "..." replaces what does not fit in `width`. 0 is for no limit.
/// `measure` gives the width of a text.
pub fn one_line(text: &[u8], width: i32, is_cut: bool, measure: impl Fn(&[u8]) -> f32) -> Line {
    const MORE: &[u8] = b"...";
    let line = text.split(|byte| *byte == b'\n').next().unwrap_or(text);
    let has_more = line.len() < text.len();
    let mut result = Line {
        text: line.to_vec(),
        is_long: false,
    };
    if width == 0 || line.is_empty() {
        return result;
    }
    result.is_long = measure(line) > (width + 1) as f32;
    if !is_cut || !(result.is_long || has_more) {
        return result;
    }

    let room = |part: &[u8], more: f32| measure(part) + more <= width as f32;
    let more = measure(MORE);
    // The whole line if not even a letter fits
    let mut kept = line.len();
    let mut cursor = 0;
    while cursor < line.len() {
        cursor = next_cursor(line, cursor);
        if !room(&line[..cursor], more) {
            break;
        }
        kept = cursor;
    }
    result.text.truncate(kept);
    result.text.extend(MORE);
    result
}

/// The height of the lines that are whole in `height`.
pub fn whole_lines(height: i32, line: f32) -> i32 {
    if line > 0.0 {
        let count = (height as f32 / line) as i32;
        (line * count as f32 + 1.0) as i32
    } else {
        height
    }
}

/// The time before a text at its end goes back to its start.
const TIME_AT_END: i32 = 6000;

/// A long text that moves. The times are in milliseconds.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Moving {
    pub offset: i32,
    /// The offset of the second copy of a line, that follows the first one. For the lines, the time spent at the end.
    pub second: i32,
    pub time: i32,
}

/// A line that goes around.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Around {
    pub length: f32,
    pub room: f32,
    /// The width of the letters of the font, that gives the speed.
    pub letters: f32,
    /// The time before it moves.
    pub delay: f32,
}

impl Moving {
    /// Moves a line that is larger than its place.
    pub fn go_around(&mut self, elapsed: i32, line: &Around) {
        self.offset = 0;
        self.second = 0;
        if line.length <= line.room {
            return;
        }
        let speed = line.letters * 0.247;
        let gap = speed * 1.5;
        let distance = line.length + gap;
        let (first, last) = (line.length * 1000.0 / speed, gap * 1000.0 / speed);
        let duration = first + last;
        let end = (line.delay + first + last) as i32;

        self.time = self.time.saturating_add(elapsed);
        if end > 0 && self.time > end {
            // From 1 to `end`, as it stays there for a while
            self.time = (self.time - 1) % end + 1;
        }
        let time = self.time as f32;
        if time >= line.delay && time < line.delay + duration {
            let part = (time - line.delay) / duration;
            self.offset = (distance * part.clamp(0.0, 1.0)) as i32;
        }
        if self.offset as f32 > line.length - (line.room - gap) {
            self.second = (self.offset as f32 - distance) as i32;
            if self.second == 0 {
                self.offset = 0;
            }
        }
    }

    /// Moves lines that are higher than their place by a pixel every `speed` milliseconds, after `delay`.
    pub fn go_down(&mut self, elapsed: i32, length: i32, room: i32, delay: i32, speed: i32) {
        if length <= room {
            return;
        }
        self.time = self.time.saturating_add(elapsed);
        if speed > 0 && self.time >= speed {
            self.offset += self.time / speed;
            self.time %= speed;
        }
        if self.offset + room >= length {
            self.offset = length - room;
            self.second += elapsed;
            if self.second >= TIME_AT_END {
                *self = Self::start(delay, speed);
            }
        }
    }

    /// A text that starts to move after `delay`.
    pub fn start(delay: i32, speed: i32) -> Self {
        Self {
            offset: 0,
            second: 0,
            time: speed - delay,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Letters of 10 pixels.
    fn measure(text: &[u8]) -> f32 {
        String::from_utf8_lossy(text).chars().count() as f32 * 10.0
    }

    fn cut(text: &str, width: i32) -> String {
        let line = one_line(text.as_bytes(), width, true, measure);
        String::from_utf8(line.text).unwrap()
    }

    #[test]
    fn long_lines() {
        assert_eq!(cut("Aladdin", 100), "Aladdin");
        assert_eq!(cut("Aladdin", 70), "Aladdin");
        assert_eq!(cut("Aladdin", 60), "Ala...");
        assert_eq!(cut("été 1990", 50), "ét...");
        assert_eq!(cut("two\nlines", 100), "two...");
        assert_eq!(cut("Aladdin", 0), "Aladdin");
        assert_eq!(cut("Aladdin", 20), "Aladdin...");
        let moving = one_line(b"Aladdin", 60, false, measure);
        assert_eq!((&moving.text[..], moving.is_long), (&b"Aladdin"[..], true));
    }

    #[test]
    fn several_lines() {
        assert!(has_lines(Lines::Auto, false, 0.0, 0, 20.0));
        assert!(has_lines(Lines::Auto, false, 40.0, 40, 20.0));
        assert!(!has_lines(Lines::Auto, false, 30.0, 30, 20.0));
        assert!(!has_lines(Lines::Auto, true, 40.0, 40, 20.0));
        assert_eq!((whole_lines(50, 20.0), whole_lines(50, 0.0)), (41, 50));
    }

    #[test]
    fn a_line_goes_around() {
        let line = Around {
            length: 300.0,
            room: 100.0,
            letters: 100.0,
            delay: 1000.0,
        };
        let mut moving = Moving::default();
        moving.go_around(1000, &line);
        assert_eq!((moving.offset, moving.second), (0, 0));
        moving.go_around(5000, &line);
        assert_eq!((moving.offset, moving.second), (123, 0));
        moving.go_around(5000, &line);
        assert_eq!((moving.offset, moving.second), (246, -91));
        moving.go_around(5000, &line);
        assert!(moving.offset < 50, "{moving:?}");
        moving.go_around(
            16,
            &Around {
                room: 300.0,
                ..line
            },
        );
        assert_eq!((moving.offset, moving.second), (0, 0));
    }

    #[test]
    fn lines_go_down() {
        let mut moving = Moving::start(1000, 100);
        moving.go_down(1000, 300, 280, 1000, 100);
        assert_eq!((moving.offset, moving.time), (1, 0));
        moving.go_down(3000, 300, 280, 1000, 100);
        assert_eq!((moving.offset, moving.second), (20, 3000));
        moving.go_down(3000, 300, 280, 1000, 100);
        assert_eq!(moving, Moving::start(1000, 100));
    }
}
