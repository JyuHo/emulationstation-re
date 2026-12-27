//! The stars of a game.

use crate::component::{Area, Pair};
use crate::image_layout::Corner;

pub const STARS: f32 = 5.0;

/// The size of the stars, once the side that is 0 follows the other one. `padding` is left, top, right and bottom.
pub fn size(size: Pair, padding: Area) -> Pair {
    let [left, top, right, bottom] = padding;
    if size[1] == 0.0 {
        [size[0], (size[0] - left - right) / STARS + top + bottom]
    } else if size[0] == 0.0 {
        [(size[1] - top - bottom) * STARS + left + right, size[1]]
    } else {
        size
    }
}

/// The corners of the stars that are filled, then those of the ones behind them.
pub fn corners(size: Pair, padding: Area, value: f32, is_right: bool) -> [Corner; 8] {
    let [mut left, mut top, right, bottom] = padding;
    let end = size[0] - left - right;
    let star = size[1] - top - bottom;
    let mut filled = star * value * STARS;
    let mut all = star * STARS;
    if padding == [0.0; 4] {
        (left, top) = (0.0, 0.0);
    } else {
        filled += left;
        all += left;
    }

    let start = end - all;
    let strips = if is_right {
        [
            (start, start + filled, top, value * STARS),
            (start, end, 0.0, STARS),
        ]
    } else {
        [(left, filled, top, value * STARS), (left, all, top, STARS)]
    };
    let round = |side: f32| (side + 0.5) as i32 as f32;
    let corner = |x: f32, y: f32, texture: Pair| Corner {
        place: [round(x), round(y)],
        texture,
    };
    let mut out = [Corner::default(); 8];
    for (corners, (start, end, top, stars)) in out.chunks_exact_mut(4).zip(strips) {
        corners.copy_from_slice(&[
            corner(start, top, [0.0, 1.0]),
            corner(start, star, [0.0, 0.0]),
            corner(end, top, [stars, 1.0]),
            corner(end, star, [stars, 0.0]),
        ]);
    }
    out
}

/// A star more, or none after the last one.
pub fn next(value: f32) -> f32 {
    let next = value + 1.0 / STARS;
    if next > 1.0 {
        0.0
    } else {
        next
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn stars() {
        assert_eq!(size([0.0, 20.0], [1.0, 2.0, 3.0, 4.0]), [74.0, 20.0]);
        assert_eq!(size([54.0, 0.0], [1.0, 2.0, 3.0, 4.0]), [54.0, 16.0]);
        assert_eq!(size([54.0, 7.0], [0.0; 4]), [54.0, 7.0]);

        let left = corners([200.0, 20.0], [0.0; 4], 0.5, false);
        assert_eq!((left[0].place, left[3].place), ([0.0, 0.0], [50.0, 20.0]));
        assert_eq!((left[3].texture, left[7].texture), ([2.5, 0.0], [5.0, 0.0]));
        assert_eq!(left[7].place, [100.0, 20.0]);
        let right = corners([200.0, 20.0], [0.0; 4], 0.5, true);
        assert_eq!(
            (right[0].place, right[3].place),
            ([100.0, 0.0], [150.0, 20.0])
        );
        assert_eq!((next(0.5), next(1.0)), (0.7, 0.0));
    }
}
