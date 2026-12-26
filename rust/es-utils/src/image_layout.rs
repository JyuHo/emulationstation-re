//! How a picture or a video fills its place: its size, what is cut, its corners, its colors and its reflection.

use crate::component::{Area, Pair};
use crate::pictures::{self, Limit};

/// A picture on the screen.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Image {
    /// The size that is drawn, before the cut.
    pub size: Pair,
    /// The size that was asked. 0 for a side that follows the other one.
    pub target: Pair,
    pub padding: Area,
    pub origin: Pair,
    /// The part that is seen, from 0 to 1.
    pub crop_start: Pair,
    pub crop_end: Pair,
    /// Whole inside the target.
    pub is_max: bool,
    /// Covers the target, and is cut.
    pub is_min: bool,
    pub is_tiled: bool,
    /// Drawings need whole pixels.
    pub is_drawing: bool,
    pub flips_x: bool,
    pub flips_y: bool,
    /// The first line of the texture is the one at the top: a video.
    pub starts_at_top: bool,
}

/// A corner: its place, and the one in the texture.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct Corner {
    pub place: Pair,
    pub texture: Pair,
}

const NOWHERE: Pair = [0.0; 2];

fn both(value: impl Fn(usize) -> f32) -> Pair {
    std::array::from_fn(value)
}

/// `Math::min` and `Math::max` of C++: the second one, if they cannot be compared.
fn smaller(a: f32, b: f32) -> f32 {
    if a < b {
        a
    } else {
        b
    }
}

fn larger(a: f32, b: f32) -> f32 {
    if a > b {
        a
    } else {
        b
    }
}

impl Image {
    /// The target without the padding.
    fn inner_target(&self) -> Pair {
        both(|i| self.target[i] - self.padding[i] - self.padding[i + 2])
    }

    /// Cuts the same part of both sides.
    fn cut(&mut self, parts: Pair) {
        let parts = parts.map(|part| part.clamp(0.0, 1.0));
        self.crop_start = parts;
        self.crop_end = parts.map(|part| 1.0 - part);
    }

    /// Finds the size and the cut for a texture of this size.
    pub fn resize(&mut self, texture: Pair) {
        let target = self.inner_target();
        self.cut(NOWHERE);
        if self.is_tiled {
            self.size = target;
            return;
        }

        let [width, height] = texture;
        let scale = both(|i| target[i] / texture[i]);
        self.size = if self.is_max {
            if scale[0] < scale[1] {
                [width * scale[0], smaller(height * scale[0], target[1])]
            } else {
                // The width comes from the height, as drawings are made from their height
                let height = height * scale[1];
                [smaller(height / texture[1] * width, target[0]), height]
            }
        } else if self.is_min {
            let by_width = scale[0] > scale[1];
            let size = texture.map(|side| side * scale[usize::from(!by_width)]);
            let cut = both(|i| (size[i] - target[i]) / (size[i] * 2.0));
            self.cut(if by_width {
                [0.0, cut[1]]
            } else {
                [cut[0], 0.0]
            });
            size
        } else {
            // A side that was not asked keeps the shape of the picture
            let from_height = |height: f32| [height / texture[1] * width, height];
            match (target[0] != 0.0, target[1] != 0.0) {
                (true, true) => target,
                (false, false) => texture,
                (false, true) => from_height(target[1]),
                (true, false) => from_height(target[0] / width * height),
            }
        };
    }

    /// The size for the other components.
    pub fn shown_size(&self) -> Pair {
        if self.is_max && self.padding != [0.0; 4] {
            let target = self.inner_target();
            let [left, top, right, bottom] = self.padding;
            if self.size[0] == target[0] {
                return [self.size[0] + left + right, self.size[1]];
            }
            if self.size[1] == target[1] {
                return [self.size[0], self.size[1] + top + bottom];
            }
        }
        both(|i| self.size[i] * (self.crop_end[i] - self.crop_start[i]))
    }

    /// The size to load the picture at. None for its own size.
    pub fn loaded_size(&self, screen: Pair) -> Option<Limit> {
        if self.size == NOWHERE {
            return None;
        }
        let whole = if self.target == NOWHERE {
            self.size
        } else {
            self.target
        };
        let mut size = (
            whole[0] - self.padding[0] - self.padding[2],
            whole[1] - self.padding[1] - self.padding[3],
        );
        let covers = self.is_min;
        if size.0 > screen[0] || size.1 > screen[1] {
            let limit = Limit {
                size: (screen[0], screen[1]),
                covers,
            };
            size = pictures::fit(size, limit);
        }
        (size.0 > 32.0 && size.1 > 32.0).then_some(Limit { size, covers })
    }

    /// The four corners: top left, bottom left, top right and bottom right.
    pub fn corners(&self, texture: Pair) -> [Corner; 4] {
        let offset = if self.padding == [0.0; 4] {
            NOWHERE
        } else {
            both(|i| self.padding[i] - (self.padding[i] + self.padding[i + 2]) * self.origin[i])
        };
        let (start, end) = if self.is_min {
            let target = self.inner_target();
            let start = both(|i| (self.size[i] - target[i]) * self.origin[i] + offset[i]);
            (start, both(|i| start[i] + target[i]))
        } else {
            (
                both(|i| self.size[i] * self.crop_start[i] + offset[i]),
                both(|i| self.size[i] * self.crop_end[i] + offset[i]),
            )
        };

        // How many times the texture is there
        let times = if self.is_tiled {
            both(|i| self.size[i] / texture[i])
        } else {
            [1.0; 2]
        };
        let (left, right) = (self.crop_start[0], self.crop_end[0] * times[0]);
        let (first, last) = (times[1] - self.crop_start[1], 1.0 - self.crop_end[1]);
        let (top, bottom) = if self.starts_at_top {
            (last, first)
        } else {
            (first, last)
        };

        let corner = |place: Pair, texture: Pair| Corner { place, texture };
        let mut corners = [
            corner(start, [left, top]),
            corner([start[0], end[1]], [left, bottom]),
            corner([end[0], start[1]], [right, top]),
            corner(end, [right, bottom]),
        ];
        for corner in &mut corners {
            if self.is_drawing {
                corner.place = corner.place.map(|side| (side + 0.5) as i32 as f32);
            }
            if self.flips_x {
                corner.texture[0] = times[0] - corner.texture[0];
            }
            if self.flips_y {
                corner.texture[1] = times[1] - corner.texture[1];
            }
        }
        corners
    }

    /// The rectangle whose corners are round.
    pub fn rounded(&self) -> Area {
        if !self.is_min {
            return [0.0, 0.0, self.size[0], self.size[1]];
        }
        let target = self.inner_target();
        let [x, y] = self.start_of(target);
        [x, y, target[0], target[1]]
    }

    /// Where a target of this size starts, from the picture.
    fn start_of(&self, target: Pair) -> Pair {
        both(|i| -((target[i] - self.size[i]) * self.origin[i]))
    }

    /// The moves for an alignment in the target: for each side, -1 is the start, 0 the middle and 1 the end.
    pub fn alignment(&self, sides: [i8; 2]) -> [Pair; 2] {
        let start = self.start_of(self.target);
        let end = both(|i| start[i] + self.target[i] - self.size[i]);
        // The end of a side also moves the other one to its start
        let vertical = match sides[1] {
            -1 => [0.0, start[1]],
            1 => [start[0], end[1]],
            _ => NOWHERE,
        };
        let horizontal = match sides[0] {
            -1 => [start[0], 0.0],
            1 => [end[0], start[1]],
            _ => NOWHERE,
        };
        [vertical, horizontal]
    }
}

/// The radius of the corners of a rectangle: below 1, it is a part of its longest side.
pub fn radius(asked: f32, size: Pair) -> f32 {
    if asked < 1.0 {
        larger(size[0], size[1]) * asked
    } else {
        asked
    }
}

/// `color` (0xRRGGBBAA) with a part of its opacity.
pub fn fade(color: u32, opacity: f32) -> u32 {
    (color & 0xFFFF_FF00) | u32::from(((color & 0xFF) as f32 * opacity) as i32 as u8)
}

/// The same with an opacity out of 255, with more decimals: they are not lost before the end.
pub fn fade_text(color: u32, opacity: u8) -> u32 {
    let seen = f64::from(color & 0xFF) * (f64::from(opacity) / 255.0);
    (color & 0xFFFF_FF00) | u32::from(seen as u8)
}

/// The opacity of a picture that appears: `faded` is how far it is, out of 255.
pub fn picture_opacity(own: u8, faded: u8) -> f32 {
    (f64::from(own) * (f64::from(faded) / 255.0) / 255.0) as f32
}

/// The opacity of a video that appears: slow, then faster. `time` goes from 0 to 1.
pub fn video_opacity(time: f32) -> f32 {
    if time >= 1.0 {
        return time;
    }
    (1.0 - f64::from(appearance(time))) as f32
}

/// The opacity of what the video replaces.
pub fn appearance(time: f32) -> f32 {
    let left = (1.0 - f64::from(time)) as f32 - 1.0;
    (left * left * left + 1.0).clamp(0.0, 1.0)
}

/// The colors of the reflection of a picture, at its top and at its bottom. `parts` is what is left of the
/// opacity there.
pub fn reflection(color: u32, opacity: f32, parts: Pair) -> [u32; 2] {
    let alpha = (f64::from(opacity * (color & 0xFF) as f32) / 255.0) as f32;
    let bottom = opacity * alpha * parts[1];
    [alpha * parts[0], bottom].map(|alpha| {
        (color & 0xFFFF_FF00).wrapping_add(u32::from((255.0 * f64::from(alpha)) as i32 as u8))
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    const IMAGE: Image = Image {
        size: [0.0; 2],
        target: [200.0, 100.0],
        padding: [0.0; 4],
        origin: [0.0; 2],
        crop_start: [0.0; 2],
        crop_end: [1.0; 2],
        is_max: false,
        is_min: false,
        is_tiled: false,
        is_drawing: false,
        flips_x: false,
        flips_y: false,
        starts_at_top: false,
    };
    const SQUARE: Pair = [50.0; 2];

    fn resized(image: Image) -> Image {
        let mut image = image;
        image.resize(SQUARE);
        image
    }

    #[test]
    fn sizes() {
        let size = |image: Image| resized(image).size;
        assert_eq!(size(IMAGE), [200.0, 100.0]);
        let target = |target: Pair| Image { target, ..IMAGE };
        assert_eq!(size(target([0.0, 100.0])), [100.0, 100.0]);
        assert_eq!(size(target([80.0, 0.0])), [80.0, 80.0]);
        assert_eq!(size(target([0.0, 0.0])), SQUARE);
        let inside = Image {
            is_max: true,
            ..IMAGE
        };
        assert_eq!(size(inside), [100.0, 100.0]);
        let with_margins = Image {
            padding: [10.0; 4],
            ..inside
        };
        assert_eq!(size(with_margins), [80.0, 80.0]);
        assert_eq!(resized(with_margins).shown_size(), [80.0, 100.0]);
    }

    #[test]
    fn a_picture_that_covers_is_cut() {
        let image = resized(Image {
            is_min: true,
            ..IMAGE
        });
        assert_eq!(image.size, [200.0, 200.0]);
        assert_eq!(
            (image.crop_start, image.crop_end),
            ([0.0, 0.25], [1.0, 0.75])
        );
        assert_eq!(image.shown_size(), [200.0, 100.0]);
        let corners = image.corners(SQUARE);
        assert_eq!(corners[3].place, [200.0, 100.0]);
        assert_eq!(
            (corners[0].texture, corners[3].texture),
            ([0.0, 0.75], [1.0, 0.25])
        );
    }

    #[test]
    fn a_tiled_picture_is_repeated() {
        let image = resized(Image {
            is_tiled: true,
            ..IMAGE
        });
        let corners = image.corners(SQUARE);
        assert_eq!(
            (corners[0].texture, corners[3].texture),
            ([0.0, 2.0], [4.0, 0.0])
        );
    }

    #[test]
    fn colors() {
        assert_eq!(fade(0x1122_33FF, 0.5), 0x1122_337F);
        assert_eq!(fade_text(0x1122_33FF, 128), 0x1122_3380);
        assert_eq!(picture_opacity(255, 255), 1.0);
        assert_eq!((video_opacity(0.0), video_opacity(1.0)), (0.0, 1.0));
        assert_eq!(
            reflection(0x1122_33FF, 1.0, [0.5, 0.0]),
            [0x1122_337F, 0x1122_3300]
        );
        assert_eq!(
            (radius(0.1, [200.0, 100.0]), radius(12.0, SQUARE)),
            (20.0, 12.0)
        );
    }

    #[test]
    fn loading() {
        let size = |image: Image| {
            resized(image)
                .loaded_size([1280.0, 720.0])
                .map(|limit| limit.size)
        };
        assert_eq!(size(IMAGE), Some((200.0, 100.0)));
        assert_eq!(
            size(Image {
                target: [20.0, 20.0],
                ..IMAGE
            }),
            None
        );
        assert_eq!(
            size(Image {
                target: [2560.0, 1440.0],
                ..IMAGE
            }),
            Some((1280.0, 720.0))
        );
    }
}
