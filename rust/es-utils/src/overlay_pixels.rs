//! The pixels of a transparent window of the standalone emulators, from those of a picture.

fn multiply(color: u8, alpha: u8) -> u8 {
    (u16::from(color) * u16::from(alpha) / 255) as u8
}

/// One premultiplied pixel in the native 32-bit ARGB order of the screen (blue, green, red, alpha on a
/// little-endian computer, red, green, blue, alpha on a big-endian one).
pub fn premultiplied_pixel(red: u8, green: u8, blue: u8, alpha: u8) -> [u8; 4] {
    let (red, green, blue) = (
        multiply(red, alpha),
        multiply(green, alpha),
        multiply(blue, alpha),
    );
    #[cfg(target_endian = "big")]
    let pixel = [red, green, blue, alpha];
    #[cfg(target_endian = "little")]
    let pixel = [blue, green, red, alpha];
    pixel
}

fn fill_stretched(
    picture: &[u8],
    window: &mut [u8],
    sizes: [(usize, usize); 2],
    pack: impl Fn(u8, u8, u8, u8) -> [u8; 4],
) {
    let [(from_width, from_height), (width, height)] = sizes;
    if [from_width, from_height, width, height].contains(&0) {
        return;
    }
    for (y, row) in window.chunks_exact_mut(width * 4).take(height).enumerate() {
        let from = (from_height - 1 - y * from_height / height) * from_width;
        for (x, pixel) in row.chunks_exact_mut(4).enumerate() {
            let place = (from + x * from_width / width) * 4;
            let Some(&[red, green, blue, alpha]) = picture.get(place..place + 4) else {
                return;
            };
            pixel.copy_from_slice(&pack(red, green, blue, alpha));
        }
    }
}

/// Stretches a picture (red, green, blue, alpha, the bottom row first) to a window (blue, green, red, alpha, the top row
/// first, with colors already multiplied by their alpha). `sizes` are those of the picture and of the window.
pub fn fill(picture: &[u8], window: &mut [u8], sizes: [(usize, usize); 2]) {
    fill_stretched(picture, window, sizes, |red, green, blue, alpha| {
        [
            multiply(blue, alpha),
            multiply(green, alpha),
            multiply(red, alpha),
            alpha,
        ]
    });
}

/// The same stretching and flipping as `fill`, for X11: the pixels are in the native 32-bit ARGB order.
/// Unlike the Wayland overlay, X11 stretches the whole picture over the screen and does not read the `.info` cutout.
pub fn fill_native(picture: &[u8], window: &mut [u8], sizes: [(usize, usize); 2]) {
    fill_stretched(picture, window, sizes, premultiplied_pixel);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_picture_is_stretched_and_turned() {
        // a red row at the bottom, a half transparent white one at the top
        let picture = [255, 0, 0, 255, 255, 255, 255, 128];
        let mut window = [9; 4 * 4 * 2];
        fill(&picture, &mut window, [(1, 2), (2, 4)]);
        let (top, bottom) = window.split_at(16);
        assert_eq!(top, [128; 16]);
        assert_eq!(bottom, [0, 0, 255, 255].repeat(4));
    }

    #[test]
    fn a_picture_that_is_too_short_does_not_stop_es() {
        let mut window = [9; 4];
        fill(&[1, 2], &mut window, [(1, 1), (1, 1)]);
        fill(&[], &mut window, [(0, 0), (1, 1)]);
        assert_eq!(window, [9; 4]);
    }

    #[test]
    fn the_native_order_follows_the_computer() {
        assert_eq!(premultiplied_pixel(255, 128, 0, 255), {
            #[cfg(target_endian = "big")]
            {
                [255, 128, 0, 255]
            }
            #[cfg(target_endian = "little")]
            {
                [0, 128, 255, 255]
            }
        });
        assert_eq!(premultiplied_pixel(255, 128, 0, 128), {
            #[cfg(target_endian = "big")]
            {
                [128, 64, 0, 128]
            }
            #[cfg(target_endian = "little")]
            {
                [0, 64, 128, 128]
            }
        });
    }
}
