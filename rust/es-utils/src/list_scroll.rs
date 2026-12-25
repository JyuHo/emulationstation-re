//! How the lists move: the button that is kept goes faster and faster, and the ends stop it or not.

use crate::unicode::{write_code, Codes};

/// A speed: how long it lasts, and the time between two moves, in milliseconds.
struct Speed {
    lasts: i32,
    delay: i32,
}

/// How fast a list goes when the button is kept.
#[derive(Clone, Copy, PartialEq)]
#[repr(u8)]
pub enum Style {
    Quick,
    Slow,
}

impl Style {
    /// The last one goes on.
    fn speeds(self) -> &'static [Speed] {
        const fn speed(lasts: i32, delay: i32) -> Speed {
            Speed { lasts, delay }
        }
        const QUICK: [Speed; 4] = [
            speed(500, 500),
            speed(2000, 114),
            speed(4000, 32),
            speed(0, 16),
        ];
        const SLOW: [Speed; 2] = [speed(500, 500), speed(0, 200)];
        match self {
            Self::Quick => &QUICK,
            Self::Slow => &SLOW,
        }
    }
}

/// What a list does at its ends.
#[derive(Clone, Copy, PartialEq)]
#[repr(u8)]
pub enum Ends {
    /// It goes on from the other one.
    Loop,
    /// The same, unless it goes fast or by several rows.
    Pause,
    Stop,
}

/// A list that moves.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Scroll {
    /// The rows of each move, 0 when it is stopped.
    pub velocity: i32,
    /// The speed: 0 for the first one.
    pub tier: i32,
    tier_time: i32,
    move_time: i32,
    /// The opacity of the letters shown over a list that goes fast.
    pub letters: u8,
}

impl Scroll {
    /// Starts to move, or stops with 0.
    pub fn start(&mut self, velocity: i32) {
        *self = Self {
            velocity,
            letters: self.letters,
            ..Self::default()
        };
    }

    /// The number of moves to do after this time, for a list of `count` rows.
    pub fn update(&mut self, elapsed: i32, count: i32, style: Style) -> i32 {
        let speeds = style.speeds();
        let last = speeds.len() as i32 - 1;
        let way = if self.tier >= last { 1 } else { -1 };
        self.letters = (i32::from(self.letters) + elapsed * way).clamp(0, 255) as u8;
        if self.velocity == 0 || count < 2 {
            return 0;
        }

        self.move_time += elapsed;
        self.tier_time += elapsed;
        let speed = |tier: i32| &speeds[tier.clamp(0, last) as usize];
        let delay = speed(self.tier).delay;
        let moves = (self.move_time / delay).max(0);
        self.move_time -= moves * delay;
        while self.tier < last && self.tier_time >= speed(self.tier).lasts {
            self.tier_time -= speed(self.tier).lasts;
            self.tier += 1;
        }
        moves
    }

    /// The row after a move. The list stops when it is at its end.
    pub fn go(&mut self, cursor: i32, by: i32, count: i32, ends: Ends) -> i32 {
        let next = cursor + by;
        let is_fast = self.tier > 0 || by.abs() > 1;
        if ends == Ends::Stop || ends == Ends::Pause && is_fast {
            let last = next.clamp(0, (count - 1).max(0));
            if last != next {
                self.velocity = 0;
                self.tier = 0;
            }
            last
        } else {
            next.rem_euclid(count.max(1))
        }
    }
}

/// The first letters of a name, for the list that goes fast: two, or one of those that are as wide as two.
pub fn first_letters(name: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    for code in Codes::new(name).take(2) {
        write_code(code, |bytes| out.extend(bytes));
        if code >= 0x800 {
            break;
        }
    }
    if out.is_empty() {
        out.extend(b"??");
    }
    out
}

/// The part of a list that is seen.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Rows {
    pub count: i32,
    pub height: f32,
    /// The height of the list.
    pub seen: f32,
}

impl Rows {
    /// The first row to draw, and the one after the last. `lines` is what the theme asks for, or 0, and `more` the
    /// rows to prepare around them.
    pub fn range(self, camera: f32, lines: i32, more: i32) -> [i32; 2] {
        if self.height <= 0.0 || self.height.is_nan() {
            return [0, 0];
        }
        let start = (camera / self.height) as i32;
        let lines = if lines > 0 {
            lines
        } else {
            (self.seen / self.height) as i32
        };
        [
            (start - more).max(0),
            (start + lines + 1 + more).min(self.count),
        ]
    }

    /// Where the list is to have this row in the middle.
    pub fn camera(self, cursor: i32) -> f32 {
        let total = self.height * self.count as f32;
        if total > self.seen && cursor < self.count {
            let middle = self.height * cursor as f32 + (self.height - self.seen) / 2.0;
            inside(middle, total, self.seen)
        } else {
            0.0
        }
    }
}

/// Keeps a list on the screen: it does not go before its start, nor after its end.
fn inside(camera: f32, total: f32, seen: f32) -> f32 {
    if camera < 0.0 {
        0.0
    } else if camera + seen > total {
        total - seen
    } else {
        camera
    }
}

/// The same with rows that do not have the same height. `start` is where the row is.
pub fn camera(heights: &[f32], cursor: usize, start: f32, seen: f32) -> f32 {
    let total = heights.iter().fold(0.0, |total, height| total + height);
    let Some(height) = heights.get(cursor).filter(|_| total > seen) else {
        return 0.0;
    };
    let target = start + height / 2.0 - seen / 2.0;
    // Goes by whole rows
    let mut camera = 0.0;
    for height in heights {
        if camera >= target {
            break;
        }
        camera += height;
    }
    inside(camera, total, seen)
}

/// Where a list is once the mouse has moved it. None if everything is seen.
pub fn dragged(camera: f32, by: i32, total: f32, seen: f32) -> Option<f32> {
    let last = total - seen;
    (last > 0.0).then(|| {
        let camera = camera + by as f32;
        let camera = if camera < 0.0 { 0.0 } else { camera };
        if camera > last {
            last
        } else {
            camera
        }
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn goes_faster() {
        let mut scroll = Scroll::default();
        scroll.start(1);
        assert_eq!((scroll.update(499, 9, Style::Quick), scroll.tier), (0, 0));
        assert_eq!((scroll.update(1, 9, Style::Quick), scroll.tier), (1, 1));
        assert_eq!((scroll.update(240, 9, Style::Quick), scroll.tier), (2, 1));
        assert_eq!(
            (scroll.update(8000, 1, Style::Quick), scroll.letters),
            (0, 0)
        );
        scroll.update(6000, 9, Style::Quick);
        assert_eq!(scroll.tier, 3);
        scroll.update(100, 9, Style::Quick);
        assert_eq!(scroll.letters, 100);
        scroll.start(0);
        assert_eq!((scroll.tier, scroll.letters), (0, 100));
    }

    #[test]
    fn ends() {
        let mut scroll = Scroll::default();
        scroll.start(1);
        assert_eq!(scroll.go(4, 1, 5, Ends::Pause), 0);
        assert_eq!(scroll.go(0, -1, 5, Ends::Loop), 4);
        assert_eq!((scroll.go(4, 1, 5, Ends::Stop), scroll.velocity), (4, 0));
        scroll.start(10);
        assert_eq!((scroll.go(1, 2, 5, Ends::Pause), scroll.velocity), (3, 10));
        assert_eq!((scroll.go(1, 10, 5, Ends::Pause), scroll.velocity), (4, 0));
    }

    #[test]
    fn letters() {
        let first = |name: &str| String::from_utf8(first_letters(name.as_bytes())).unwrap();
        assert_eq!(first("Sonic"), "So");
        assert_eq!(first("éa1"), "éa");
        assert_eq!(first("漢字"), "漢");
        assert_eq!((first("a漢字"), first("")), ("a漢".into(), "??".into()));
    }

    #[test]
    fn rows_on_the_screen() {
        let rows = Rows {
            count: 100,
            height: 20.0,
            seen: 200.0,
        };
        assert_eq!(
            (rows.range(0.0, 0, 0), rows.range(1850.0, 0, 2)),
            ([0, 11], [90, 100])
        );
        assert_eq!(
            (rows.camera(2), rows.camera(50), rows.camera(99)),
            (0.0, 910.0, 1800.0)
        );
        assert_eq!(Rows { count: 5, ..rows }.camera(3), 0.0);

        let heights = [10.0, 30.0, 10.0, 30.0, 10.0];
        assert_eq!(camera(&heights, 0, 0.0, 40.0), 0.0);
        assert_eq!(camera(&heights, 2, 40.0, 40.0), 40.0);
        assert_eq!(camera(&heights, 4, 80.0, 40.0), 50.0);
        assert_eq!(camera(&heights, 4, 80.0, 100.0), 0.0);
        assert_eq!(dragged(10.0, -50, 90.0, 40.0), Some(0.0));
        assert_eq!(
            (dragged(10.0, 50, 90.0, 40.0), dragged(0.0, 5, 30.0, 40.0)),
            (Some(50.0), None)
        );
    }
}
