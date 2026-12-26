//! The letters: their place in the pictures that hold them for the graphics card, and their corners on the screen.

use crate::animation::mix_colors;
use crate::frame_probe::Vertex;

/// The empty space around the letters, for the shaders that draw around them.
pub const PADDING: i32 = 6;

/// A picture that holds letters, row after row.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Atlas {
    pub width: i32,
    pub height: i32,
    /// Where the next letter goes
    pub x: i32,
    pub y: i32,
    pub row_height: i32,
}

impl Atlas {
    /// The side of a new one, for letters of this size.
    pub fn side(font_size: i32, letter: (i32, i32)) -> i32 {
        let largest = letter.0.max(letter.1) + PADDING * 2;
        (font_size * 6).max(largest).min(1024)
    }

    /// The place for a letter. None if it is full.
    pub fn place(&mut self, (width, height): (i32, i32)) -> Option<(i32, i32)> {
        if width >= self.width || height >= self.height {
            return None;
        }
        let (last_x, last_y) = (self.width - width - PADDING, self.height - height - PADDING);
        if self.x >= last_x && self.y + self.row_height < last_y {
            (self.x, self.y) = (0, self.y + self.row_height + PADDING);
            self.row_height = 0;
        }
        if self.x >= last_x || self.y >= last_y {
            return None;
        }
        let place = (self.x, self.y);
        self.x += width + PADDING;
        self.row_height = self.row_height.max(height);
        Some(place)
    }
}

/// A letter of a font.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Glyph {
    /// In its picture, that is 1 wide and 1 high: where it starts, then its size
    pub place: [f32; 4],
    /// On the screen
    pub size: [f32; 2],
    /// From where it is written to its left and to its top
    pub bearing: [f32; 2],
    pub advance: f32,
}

/// The corners of a letter whose left and top are there, for a strip of triangles: the first and the last ones are there
/// twice, so that nothing is drawn between two letters.
pub fn corners(glyph: &Glyph, left: f32, top: f32, color: u32, is_rounded: bool) -> [Vertex; 6] {
    let [u, v, u_size, v_size] = glyph.place;
    let round = |value: f32| {
        if is_rounded {
            (value + 0.5) as i32 as f32
        } else {
            value
        }
    };
    let corner = |is_right: bool, is_bottom: bool| {
        let or_zero = |is_there: bool, size: f32| if is_there { size } else { 0.0 };
        Vertex {
            place: [
                round(left + or_zero(is_right, glyph.size[0])),
                round(top + or_zero(is_bottom, glyph.size[1])),
                u + or_zero(is_right, u_size),
                v + or_zero(is_bottom, v_size),
            ],
            color,
            saturation: 1.0,
            corner_radius: 0.0,
            shader: std::ptr::null(),
        }
    };
    let (first, last) = (corner(false, false), corner(true, true));
    [
        first,
        first,
        corner(false, true),
        corner(true, false),
        last,
        last,
    ]
}

/// Colors the letters from one color at the top of the text to another one at its bottom.
pub fn gradient(letters: &mut [Vertex], top: u32, bottom: u32) {
    let mut lowest = -1.0;
    for letter in letters.chunks_exact(6) {
        let y = letter[2].place[1];
        if lowest == -1.0 || lowest < y {
            lowest = y;
        }
    }
    for letter in letters.chunks_exact_mut(6) {
        let color = |y: f32| mix_colors(top, bottom, if lowest == 0.0 { 1.0 } else { y / lowest });
        let (above, below) = (color(letter[1].place[1]), color(letter[2].place[1]));
        for (corner, color) in letter[1..5].iter_mut().zip([above, below, above, below]) {
            corner.color = color;
        }
        letter[0] = letter[1];
        letter[5] = letter[4];
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn atlas() {
        assert_eq!(Atlas::side(20, (10, 10)), 120);
        assert_eq!(Atlas::side(20, (200, 10)), 212);
        assert_eq!(Atlas::side(500, (200, 10)), 1024);
        let mut atlas = Atlas {
            width: 40,
            height: 40,
            ..Atlas::default()
        };
        assert_eq!(atlas.place((10, 5)), Some((0, 0)));
        assert_eq!(atlas.place((10, 8)), Some((16, 0)));
        assert_eq!(atlas.place((10, 8)), Some((0, 14)));
        assert_eq!(atlas.place((10, 30)), None);
        assert_eq!(atlas.place((40, 1)), None);
    }

    #[test]
    fn letters() {
        let glyph = Glyph {
            place: [0.25, 0.5, 0.25, 0.125],
            size: [10.0, 20.0],
            ..Glyph::default()
        };
        let mut corners = corners(&glyph, 1.6, 2.0, 7, true);
        assert_eq!(
            corners.map(|corner| corner.place[0]),
            [2.0, 2.0, 2.0, 12.0, 12.0, 12.0]
        );
        assert_eq!(corners[4].place, [12.0, 22.0, 0.5, 0.625]);
        gradient(&mut corners, 0x0000_0000, 0xffff_ffff);
        assert_eq!(corners[2].color, 0xffff_ffff);
        assert_eq!(corners[5].color, 0xffff_ffff);
        assert_eq!(corners[0].color, corners[3].color);
        assert_ne!(corners[0].color, corners[2].color);
    }
}
