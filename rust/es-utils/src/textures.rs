//! The size at which the pictures on the screen are read again, and the memory that they take.

use crate::pictures::{fit_pixels, round, Limit, Pair};

impl Limit {
    /// Nothing was asked yet.
    fn is_empty(&self) -> bool {
        self.size.0 <= 1.0 && self.size.1 <= 1.0
    }
}

fn is_empty<T: PartialEq + Default>(size: Pair<T>) -> bool {
    size == (T::default(), T::default())
}

fn round_pair(size: Pair<f32>) -> Pair<i32> {
    (round(size.0), round(size.1))
}

/// The bytes of a picture in the memory of the graphics card, with its copies that are 2, 4, 8... times smaller if it
/// has them.
pub fn bytes(size: Pair<i32>, has_smaller_copies: bool) -> usize {
    let length = |length: i32| usize::try_from(length).unwrap_or(0);
    let (mut width, mut height) = (length(size.0), length(size.1));
    let mut total = width * height * 4;
    if total == 0 || !has_smaller_copies {
        return total;
    }
    while width > 1 || height > 1 {
        width = (width / 2).max(1);
        height = (height / 2).max(1);
        total += width * height * 4;
    }
    total
}

/// Whether a new limit replaces the one of a picture: only if it is larger. `own` is the size of the picture in its
/// file, zero until it is read.
pub fn is_larger_limit(own: Pair<f32>, limit: Limit, new: Limit) -> bool {
    if is_empty(own) {
        return limit.is_empty()
            || new.size.0 > limit.size.0
            || new.size.1 > limit.size.1
            || new.covers != limit.covers;
    }
    let own = round_pair(own);
    let shown = |limit: Limit| {
        let max = (limit.size.0 as i32, limit.size.1 as i32);
        fit_pixels(own, max, limit.covers)
    };
    let (old, new) = (shown(limit), shown(new));
    new.0 > old.0 || new.1 > old.1
}

/// Whether a picture kept in `size` has enough pixels for its limit, or all those of its file.
pub fn has_enough_pixels(size: Pair<i32>, own: Pair<f32>, limit: Limit) -> bool {
    is_empty(size)
        || is_empty(own)
        || limit.is_empty()
        || round_pair(own) == size
        || limit.size.0 as i32 <= size.0
        || limit.size.1 as i32 <= size.1
        || own.0 <= size.0 as f32
        || own.1 <= size.1 as f32
}

/// Whether a picture is read in its limit, instead of the size of the screen.
pub fn is_limit_used(limit: Limit, screen: Pair<i32>) -> bool {
    !limit.is_empty() && limit.size.0 < screen.0 as f32 && limit.size.1 < screen.1 as f32
}

/// Whether a drawing (SVG) is to be drawn again to be shown in the size `asked`. `next` is the size of the next time.
pub fn grow_drawing(size: Pair<f32>, asked: Pair<f32>, next: &mut Pair<f32>) -> bool {
    let (now, rounded) = (round_pair(size), round_pair(asked));
    let is_too_small = now.1 < rounded.1 && now.0 != rounded.0;
    if is_too_small && asked.1 >= next.1 {
        *next = asked;
    }
    is_too_small
}

/// Whether a picture is to be read again, with a larger limit, to be shown in the size `asked`. `size` is the one it is
/// kept in, zero until it is read.
pub fn grow_picture(
    size: Pair<i32>,
    own: Pair<f32>,
    asked: Pair<f32>,
    screen: Pair<i32>,
    limit: &mut Limit,
) -> bool {
    let (width, height) = round_pair(asked);
    if limit.is_empty() || width >= screen.0 || height >= screen.1 {
        return false;
    }
    let asked = (width as f32, height as f32);
    let is_too_small = if is_empty(size) {
        asked.0 > limit.size.0 && asked.1 > limit.size.1
    } else {
        let own = round_pair(own);
        size.1 < height && size.0 < width && own.1 >= height && own.0 > width
    };
    if is_too_small {
        limit.size = asked;
    }
    is_too_small
}

#[cfg(test)]
mod tests {
    use super::*;

    const SCREEN: Pair<i32> = (1920, 1080);

    const fn whole(width: f32, height: f32) -> Limit {
        Limit {
            size: (width, height),
            covers: false,
        }
    }

    #[test]
    fn memory() {
        assert_eq!(bytes((4, 2), false), 32);
        assert_eq!(bytes((4, 2), true), 32 + 8 + 4);
        assert_eq!(bytes((1, 1), true), 4);
        assert_eq!(bytes((0, 5), true), 0);
        assert_eq!(bytes((-3, 5), false), 0);
    }

    #[test]
    fn limits() {
        let own = (400.0, 200.0);
        let limit = whole(100.0, 100.0);
        assert!(is_larger_limit(own, limit, whole(200.0, 100.0)));
        // The width stops both
        assert!(!is_larger_limit(own, limit, whole(100.0, 500.0)));
        assert!(!is_larger_limit(own, limit, whole(50.0, 50.0)));
        // The size of the file is not known yet
        assert!(is_larger_limit((0.0, 0.0), limit, whole(100.0, 500.0)));
        assert!(is_larger_limit(
            (0.0, 0.0),
            whole(0.0, 0.0),
            whole(0.0, 0.0)
        ));
        assert!(!is_larger_limit((0.0, 0.0), limit, limit));
        let covering = Limit {
            covers: true,
            ..limit
        };
        assert!(is_larger_limit((0.0, 0.0), limit, covering));

        assert!(is_limit_used(limit, SCREEN));
        assert!(!is_limit_used(whole(100.0, 1080.0), SCREEN));
        assert!(!is_limit_used(whole(1.0, 1.0), SCREEN));
    }

    #[test]
    fn pixels() {
        let own = (400.0, 200.0);
        assert!(!has_enough_pixels((100, 50), own, whole(200.0, 100.0)));
        assert!(has_enough_pixels((100, 50), own, whole(100.0, 100.0)));
        assert!(has_enough_pixels((400, 200), own, whole(900.0, 900.0)));
        assert!(has_enough_pixels((0, 0), own, whole(900.0, 900.0)));
        assert!(has_enough_pixels((100, 50), own, whole(1.0, 1.0)));
    }

    #[test]
    fn drawings() {
        let mut next = (100.0, 50.0);
        assert!(grow_drawing((100.0, 50.0), (200.0, 100.0), &mut next));
        assert_eq!(next, (200.0, 100.0));
        // A larger size is already expected
        assert!(grow_drawing((100.0, 50.0), (120.0, 60.0), &mut next));
        assert_eq!(next, (200.0, 100.0));
        assert!(!grow_drawing((100.0, 50.0), (100.0, 80.0), &mut next));
        assert!(!grow_drawing((100.0, 50.0), (80.0, 40.0), &mut next));
    }

    #[test]
    fn larger_pictures() {
        let own = (400.0, 200.0);
        let grow = |size, asked, mut limit| {
            grow_picture(size, own, asked, SCREEN, &mut limit).then_some(limit.size)
        };
        let limit = whole(100.0, 100.0);
        let larger = Some((200.0, 100.0));
        assert_eq!(grow((100, 50), (200.4, 99.6), limit), larger);
        // More than what the file has, or than the screen
        assert_eq!(grow((100, 50), (400.0, 200.0), limit), None);
        assert_eq!(grow((100, 50), (1920.0, 100.0), limit), None);
        assert_eq!(grow((100, 50), (200.0, 100.0), whole(0.0, 0.0)), None);
        // Not read yet
        assert_eq!(grow((0, 0), (900.0, 300.0), limit), Some((900.0, 300.0)));
        assert_eq!(grow((0, 0), (900.0, 100.0), limit), None);
    }
}
