//! The windows of RetroAchievements: the place of what they show.

/// Of the menu, unless it fills the screen.
fn window_width(screen: [f32; 2]) -> f32 {
    (screen[1] * 1.125).min(screen[0] * 0.90)
}

/// One game, or one achievement: a picture, then a title above a smaller text.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Row {
    pub height: f32,
    /// The empty space, the title, the text and the empty space, as parts of the height
    pub lines: [f32; 4],
    /// The width of the picture then of the space after it, as parts of the window
    pub columns: [f32; 2],
    /// In pixels
    pub picture: f32,
}

pub fn row(screen: [f32; 2], title: f32, text: f32) -> Row {
    let pixels = |size: f64| f64::from(screen[1]) * (size / 720.0);
    let space = pixels(10.0);
    let height = ((pixels(48.0) + space) as f32).max(title + text).trunc();
    let above = ((height - title - text) / height / 2.0).max(0.0);
    let (title, text) = (title / height, text / height);
    let width = f64::from(window_width(screen));
    let picture = f64::from(height) - space;
    Row {
        height,
        lines: [above, title, text, (1.0 - above - title - text).max(0.0)],
        columns: [(picture / width) as f32, (space / width) as f32],
        picture: picture as f32,
    }
}

/// How many achievements the user has.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Won {
    pub softcore: i32,
    pub hardcore: i32,
    pub total: i32,
}

impl Won {
    pub fn percent(&self) -> i32 {
        if self.total == 0 {
            return 0;
        }
        (f64::from(self.softcore as f32 * 100.0 / self.total as f32) + 0.5) as i32
    }

    /// The part of a number of pixels. The numbers come from the network: a bar never leaves its place.
    fn part(&self, won: i32, pixels: i32) -> f32 {
        if self.total <= 0 {
            return 0.0;
        }
        let won = i64::from(won.clamp(0, self.total));
        (i64::from(pixels) * won / i64::from(self.total)) as f32
    }
}

/// The bar of a game, and its text under it.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Bar {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
    /// The length of each color. 0 for the softcore one if the other one hides it
    pub softcore: f32,
    pub hardcore: f32,
    pub text_x: f32,
    pub text_y: f32,
    pub text_width: f32,
}

pub fn bar(size: [f32; 2], screen_height: f32, won: &Won) -> Bar {
    let height = screen_height * 0.008;
    let margin = size[0] * 0.1;
    let x = margin.trunc();
    let width = (f64::from(size[0]) - 2.0 * f64::from(x)) as i32;
    let is_softcore_seen = won.softcore > won.hardcore;
    Bar {
        x,
        y: size[1] / 2.0 - 1.5 * height,
        width: width as f32,
        height,
        softcore: if is_softcore_seen {
            won.part(won.softcore, width)
        } else {
            0.0
        },
        hardcore: won.part(won.hardcore, width),
        text_x: margin,
        text_y: (size[1] + height) / 2.0,
        text_width: size[0] - 2.0 * margin,
    }
}

/// The sizes of the texts above the achievements of a game.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Summary {
    /// Of the window
    pub width: f32,
    pub line: f32,
    pub letter: f32,
    pub labels: f32,
    pub values: f32,
}

/// Their places, from the left of the window and the top of the summary: three lines, with a dot of the color of the
/// bar before the first two.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct SummaryPlaces {
    pub dot: f32,
    pub dots_x: f32,
    pub dots_y: [f32; 2],
    pub labels_x: f32,
    pub values_x: f32,
    pub bar_x: f32,
    pub bar_y: f32,
    pub bar_width: f32,
}

pub fn summary(sizes: &Summary) -> SummaryPlaces {
    let Summary {
        width,
        line,
        letter,
        labels,
        values,
    } = *sizes;
    let x = width * 0.05;
    let dot = letter * 0.6;
    // The columns stay in place unless the texts of the language are too long
    let values_end = (x + dot * 4.0 + labels + values).max(width * 0.43);
    let bar_x = (values_end + dot * 2.0).max(width * 0.48);
    let first = (line - dot) / 2.0;
    SummaryPlaces {
        dot,
        dots_x: x,
        dots_y: [first, line + first],
        labels_x: x + dot * 2.0,
        values_x: values_end - values,
        bar_x,
        bar_y: line * 0.5,
        bar_width: width * 0.8 - bar_x,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const SCREEN: [f32; 2] = [1280.0, 720.0];

    #[test]
    fn rows() {
        let small = row(SCREEN, 20.0, 9.0);
        assert_eq!((small.height, small.picture), (58.0, 48.0));
        assert_eq!(small.lines, [0.25, 20.0 / 58.0, 9.0 / 58.0, 0.25]);
        assert_eq!(small.columns, [48.0 / 810.0, 10.0 / 810.0]);
        // The texts are higher than the picture
        assert_eq!(row(SCREEN, 60.0, 40.0).lines, [0.0, 0.6, 0.4, 0.0]);
        assert_eq!(window_width([1000.0, 2000.0]), 900.0);
    }

    #[test]
    fn bars() {
        let won = |softcore, hardcore, total| Won {
            softcore,
            hardcore,
            total,
        };
        let lengths = |won: Won| {
            let bar = bar([200.0, 50.0], 1000.0, &won);
            assert_eq!((bar.x, bar.width, bar.height), (20.0, 160.0, 8.0));
            (bar.softcore, bar.hardcore)
        };
        assert_eq!(lengths(won(8, 4, 16)), (80.0, 40.0));
        assert_eq!(lengths(won(4, 4, 16)), (0.0, 40.0));
        assert_eq!(lengths(won(1, 1, 0)), (0.0, 0.0));
        assert_eq!(lengths(won(i32::MAX, -5, 16)), (160.0, 0.0));
        assert_eq!(won(1, 0, 3).percent(), 33);
        assert_eq!(won(1, 0, 8).percent(), 13);
        assert_eq!(won(1, 0, 0).percent(), 0);
    }

    #[test]
    fn long_summary() {
        let sizes = Summary {
            width: 1000.0,
            line: 20.0,
            letter: 10.0,
            labels: 100.0,
            values: 50.0,
        };
        let places = summary(&sizes);
        assert_eq!((places.values_x, places.bar_x), (380.0, 480.0));
        assert_eq!(places.dots_y, [7.0, 27.0]);
        let long = summary(&Summary {
            labels: 500.0,
            ..sizes
        });
        assert_eq!((long.values_x, long.bar_x), (574.0, 636.0));
        assert_eq!(long.bar_x + long.bar_width, 800.0);
    }
}
