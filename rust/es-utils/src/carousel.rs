//! The place of a carousel, whose end is followed by its start.

/// Back in the carousel once it has gone over one of its ends.
fn around(place: f32, count: f32) -> f32 {
    let place = if place < 0.0 { place + count } else { place };
    if place >= count {
        place - count
    } else {
        place
    }
}

/// Where to go to be on an item by the shortest way: it can be before the start or after the end.
pub fn nearest(from: f32, to: f32, count: f32) -> f32 {
    let distance = (to - from).abs();
    if (to - count - from).abs() < distance {
        to - count
    } else if (to + count - from).abs() < distance {
        to + count
    } else {
        to
    }
}

/// The place at a time of the move, that goes from 0 to 1: fast, then slower.
pub fn slide(from: f32, to: f32, count: f32, time: f32) -> f32 {
    let left = (1.0 - f64::from(1.0 - time).powf(5.0)) as f32;
    let part = (1.01 * left.clamp(0.0, 1.0)).min(1.0);
    around(from + (to - from) * part.clamp(0.0, 1.0), count)
}

/// The item ten further. The carousel does not move if it is shorter.
pub fn ten_further(cursor: i32, is_forward: bool, count: i32) -> i32 {
    let by = if is_forward { 10 } else { -10 };
    if by >= count {
        return cursor;
    }
    let next = cursor + by;
    let next = if next < 0 { next + count } else { next };
    if next >= count {
        next - count
    } else {
        next
    }
}

/// How the mouse moves a carousel.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Drag {
    /// The pixels since the last time.
    pub by: i32,
    /// The length of the carousel, and the number of its items on the screen.
    pub length: f32,
    pub shown: i32,
    pub is_wheel: bool,
}

impl Drag {
    /// The place of the carousel after the move, and its item.
    pub fn go(self, from: f32, count: i32) -> (f32, i32) {
        let mut speed = if self.shown > 1 {
            self.length / self.shown as f32
        } else {
            100.0
        };
        if self.is_wheel {
            speed *= 2.0;
        }
        let place = from + self.by as f32 / speed;
        let place = if place < 0.0 {
            place + count as f32
        } else if place >= count as f32 {
            place - count as f32
        } else {
            place
        };
        let item = (f64::from(place) + 0.5) as i32;
        let item = if item < 0 {
            item + count
        } else if item >= count {
            item - count
        } else {
            item
        };
        (place, item)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn shortest_way() {
        assert_eq!(
            (
                nearest(0.0, 3.0, 10.0),
                nearest(9.0, 0.0, 10.0),
                nearest(0.0, 9.0, 10.0)
            ),
            (3.0, 10.0, -1.0)
        );
        assert_eq!(
            (slide(9.0, 10.0, 10.0, 0.0), slide(9.0, 10.0, 10.0, 1.0)),
            (9.0, 0.0)
        );
        assert_eq!(slide(0.0, -1.0, 10.0, 1.0), 9.0);
        let middle = slide(0.0, 4.0, 10.0, 0.5);
        assert!((3.9..3.92).contains(&middle), "{middle}");
    }

    #[test]
    fn far_and_with_the_mouse() {
        assert_eq!(
            (
                ten_further(5, true, 12),
                ten_further(5, false, 12),
                ten_further(5, true, 10)
            ),
            (3, 7, 5)
        );
        let drag = Drag {
            by: 60,
            length: 500.0,
            shown: 5,
            is_wheel: false,
        };
        assert_eq!(drag.go(1.0, 4), (1.6, 2));
        assert_eq!(drag.go(3.0, 4), (3.6, 0));
        assert_eq!(
            Drag {
                is_wheel: true,
                by: -60,
                ..drag
            }
            .go(0.0, 4),
            (3.7, 0)
        );
    }
}
