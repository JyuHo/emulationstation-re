//! The pixels of a transparent window of Windows, from those of a picture.

/// Stretches a picture (red, green, blue, alpha, the bottom row first) to a window (blue, green, red, alpha, the top row
/// first, with colors already multiplied by their alpha). `sizes` are those of the picture and of the window.
pub fn fill(picture: &[u8], window: &mut [u8], sizes: [(usize, usize); 2]) {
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
            let multiply = |color: u8| (u16::from(color) * u16::from(alpha) / 255) as u8;
            pixel.copy_from_slice(&[multiply(blue), multiply(green), multiply(red), alpha]);
        }
    }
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
}
