//! The frames of the menus, whose corners keep their size while the rest is stretched.

use crate::component::Pair;
use crate::image_layout::Corner;

/// The place of the start and the length of the three parts of a side.
fn parts(start: f32, corner: f32, middle: f32) -> [Pair; 3] {
    [
        [start, corner],
        [start + corner, middle],
        [start + corner + middle, corner],
    ]
}

/// The four corners of the nine parts of a frame, row after row. `padding` is left, top, right and bottom.
pub fn nine_parts(size: Pair, corner: Pair, padding: [f32; 4], texture: Pair) -> [[Corner; 4]; 9] {
    let shown: [_; 2] = std::array::from_fn(|i| {
        let middle = size[i] - corner[i] * 2.0 - padding[i] - padding[i + 2];
        parts(padding[i], corner[i], middle)
    });
    // The texture starts at its bottom, and the screen at its top
    let read: [_; 2] = std::array::from_fn(|i| {
        let (start, way) = if i == 0 { (0.0, 1.0) } else { (1.0, -1.0) };
        let middle = way * (texture[i] - corner[i] * 2.0) / texture[i];
        parts(start, way * corner[i] / texture[i], middle)
    });

    std::array::from_fn(|part| {
        let at = [part % 3, part / 3];
        let place = |of: &[[Pair; 3]; 2], end: [bool; 2]| -> Pair {
            std::array::from_fn(|i| {
                let [start, length] = of[i][at[i]];
                if end[i] {
                    start + length
                } else {
                    start
                }
            })
        };
        [[false, false], [false, true], [true, false], [true, true]].map(|end| Corner {
            place: place(&shown, end),
            texture: place(&read, end),
        })
    })
}

/// How much of the first color there is in a color that goes to another one and back, each in `duration`.
pub fn pulse(time: f32, duration: f32) -> f32 {
    (duration - time).abs() / duration
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn corners_keep_their_size() {
        let parts = nine_parts([100.0, 60.0], [10.0; 2], [1.0, 2.0, 3.0, 4.0], [40.0, 50.0]);
        let place = |part: usize, corner: usize| parts[part][corner].place;
        assert_eq!((place(0, 0), place(0, 3)), ([1.0, 2.0], [11.0, 12.0]));
        assert_eq!((place(4, 0), place(4, 3)), ([11.0, 12.0], [87.0, 46.0]));
        assert_eq!((place(8, 0), place(8, 3)), ([87.0, 46.0], [97.0, 56.0]));
        assert_eq!(parts[0][0].texture, [0.0, 1.0]);
        assert_eq!(parts[4][0].texture, [0.25, 0.8]);
        let [right, bottom] = parts[8][3].texture;
        assert!(right == 1.0 && bottom.abs() < 1e-6);
    }

    #[test]
    fn colors_go_and_come_back() {
        assert_eq!(
            [0.0, 50.0, 100.0, 150.0].map(|time| pulse(time, 100.0)),
            [1.0, 0.5, 0.0, 0.5]
        );
    }
}
