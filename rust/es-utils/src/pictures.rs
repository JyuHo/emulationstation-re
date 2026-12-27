//! The size at which a picture is kept in memory, and the changes of its pixels.

/// A width and a height.
pub type Pair<T> = (T, T);

/// The size asked for a picture.
#[derive(Clone, Copy)]
pub struct Limit {
    pub size: Pair<f32>,
    /// Whether the picture covers this size, instead of being whole in it.
    pub covers: bool,
}

/// To the nearest whole number, as `Math::round` of C++.
pub(crate) fn round(number: f32) -> i32 {
    (f64::from(number) + 0.5) as i32
}

/// The smallest size that covers `limit`, with the shape of the picture.
fn cover(size: Pair<f32>, limit: Pair<f32>) -> Pair<f32> {
    if size.0 == 0.0 || size.1 == 0.0 {
        return size;
    }
    let by_width = limit.0 / size.0;
    let by_height = limit.1 / size.1;
    if size.0 * by_height < limit.0 {
        (limit.0, size.1 * by_width)
    } else {
        (size.0 * by_height, limit.1)
    }
}

/// The largest size that is whole in `limit`, with the shape of the picture. Or the one that covers it.
pub fn fit(size: Pair<f32>, limit: Limit) -> Pair<f32> {
    if limit.covers {
        return cover(size, limit.size);
    }
    let (mut width, mut height) = size;
    if width == 0.0 || height == 0.0 {
        return size;
    }
    let max = limit.size;
    let scale = larger(max.0 / width, max.1 / height);
    height *= scale;
    width *= scale;
    if width > max.0 {
        height = height * max.0 / width;
        width = max.0;
    }
    if height > max.1 {
        width = width * max.1 / height;
        height = max.1;
    }
    (width, height)
}

/// `std::max`, that keeps the first of two numbers that cannot be compared.
fn larger<T: PartialOrd>(a: T, b: T) -> T {
    if a < b {
        b
    } else {
        a
    }
}

/// The same in whole pixels, each step without its decimals.
pub fn fit_pixels(size: Pair<i32>, limit: Pair<i32>, covers: bool) -> Pair<i32> {
    if covers {
        let floats = |pair: Pair<i32>| (pair.0 as f32, pair.1 as f32);
        let (width, height) = cover(floats(size), floats(limit));
        return (width as i32, height as i32);
    }
    let (mut width, mut height) = size;
    if width == 0 || height == 0 {
        return size;
    }
    let scaled =
        |value: i32, by: i32, of: i32| (f64::from(value) * f64::from(by) / f64::from(of)) as i32;
    let scale = larger(
        f64::from(limit.0) / f64::from(width),
        f64::from(limit.1) / f64::from(height),
    );
    height = (f64::from(height) * scale) as i32;
    width = (f64::from(width) * scale) as i32;
    if width > limit.0 {
        height = scaled(height, limit.0, width);
        width = limit.0;
    }
    if height > limit.1 {
        width = scaled(width, limit.1, height);
        height = limit.1;
    }
    (width, height)
}

/// The size at which a picture is kept: as asked, never larger than itself nor than the screen.
pub fn kept_size(size: Pair<i32>, limit: Limit, screen: Pair<i32>) -> Pair<i32> {
    let max = (round(limit.size.0), round(limit.size.1));
    if max.0 <= 0 || max.1 <= 0 || (size.0 <= max.0 && size.1 <= max.1) {
        return size;
    }
    let mut kept = fit_pixels(size, max, limit.covers);
    if screen.0 > 0 && screen.1 > 0 && (kept.0 > screen.0 || kept.1 > screen.1) {
        kept = fit_pixels(kept, screen, false);
    }
    let is_smaller = kept.0 > 0 && kept.1 > 0 && kept.0 <= size.0 && kept.1 <= size.1;
    if is_smaller {
        kept
    } else {
        size
    }
}

/// The size of a drawing (SVG): the last one that was asked, or its own one made larger to fit.
pub fn drawing_size(own: Pair<f32>, asked: Option<Pair<f32>>, limit: Option<Limit>) -> Pair<f32> {
    let height = match (asked, limit) {
        (Some(asked), _) => asked.1,
        (None, Some(limit)) if own.0 < limit.size.0 && own.1 < limit.size.1 => fit(own, limit).1,
        _ => return own,
    };
    ((height * own.0) / own.1, height)
}

/// The pixels of a drawing: `size`, in the limit and never larger than the screen.
pub fn drawing_pixels(
    own: Pair<f32>,
    size: Pair<f32>,
    limit: Option<Limit>,
    screen: Pair<i32>,
) -> Pair<i32> {
    let mut width = round(size.0);
    let mut height = round(size.1);
    if width == 0 {
        width = round((height as f32 / own.1) * own.0);
    } else if height == 0 {
        height = round((width as f32 / own.0) * own.1);
    }
    if let Some(limit) =
        limit.filter(|limit| width as f32 > limit.size.0 || height as f32 > limit.size.1)
    {
        let max = (round(limit.size.0), round(limit.size.1));
        let fitted = fit_pixels((width, height), max, limit.covers);
        if fitted.0 == max.0 {
            width = fitted.0;
            height = round((width as f32 * own.1) / own.0);
        } else {
            height = fitted.1;
            width = round((height as f32 * own.0) / own.1);
        }
    }
    if screen.0 > 0 && screen.1 > 0 && (width > screen.0 || height > screen.1) {
        let by_width = f64::from(screen.0) / f64::from(width);
        let by_height = f64::from(screen.1) / f64::from(height);
        let scale = if by_height < by_width {
            by_height
        } else {
            by_width
        };
        width = round((f64::from(width) * scale) as f32).max(1);
        height = round((f64::from(height) * scale) as f32).max(1);
    }
    (width, height)
}

/// Puts the rows of pixels of 4 bytes in the other order, as the graphics card wants them.
pub fn flip(pixels: &mut [u8], width: usize) {
    if width == 0 {
        return;
    }
    let mut rows = pixels.chunks_exact_mut(width * 4);
    while let (Some(first), Some(last)) = (rows.next(), rows.next_back()) {
        first.swap_with_slice(last);
    }
}

const PNG: &[u8] = b"\x89PNG\r\n\x1a\n";

/// The gamma that a PNG file gives, before its colors: 100,000 is 1. 0 if it gives none.
fn png_gamma(file: &[u8]) -> u32 {
    let number = |bytes: &[u8]| bytes.try_into().map_or(0, u32::from_be_bytes);
    let mut rest = file.get(PNG.len()..).unwrap_or_default();
    while rest.len() >= 12 {
        let length = number(&rest[..4]) as usize;
        let kind = &rest[4..8];
        if length > rest.len() - 12 || kind == b"IDAT" || kind == b"PLTE" {
            break;
        }
        if kind == b"gAMA" && length == 4 {
            return number(&rest[8..12]);
        }
        rest = &rest[length + 12..];
    }
    0
}

/// How the colors of a PNG file are to be changed.
#[derive(Debug, PartialEq)]
pub enum Colors {
    AsTheyAre,
    /// The new value of each level of red, green and blue.
    Table(Box<[u8; 256]>),
    /// Not with a table.
    Unknown,
}

pub fn is_png(file: &[u8]) -> bool {
    file.starts_with(PNG)
}

/// With the same rounding and limits as libpng.
pub fn png_colors(file: &[u8]) -> Colors {
    let gamma = png_gamma(file);
    if gamma == 0 {
        return Colors::AsTheyAre;
    }
    let display = 2.2 * f64::from(gamma) / 100_000.0;
    let exponent = (100_000.0 / display).round() / 100_000.0;
    if display >= 0.95 && exponent >= 0.95 {
        return Colors::AsTheyAre;
    }
    let has_bytes = file.len() >= 33 && file[24] == 8;
    if !has_bytes || !(1000..=1_000_000).contains(&gamma) {
        return Colors::Unknown;
    }
    let table = std::array::from_fn(|i| (255.0 * (i as f64 / 255.0).powf(exponent)).round() as u8);
    Colors::Table(Box::new(table))
}

/// Changes the red, the green and the blue of pixels of 4 bytes.
pub fn change_colors(pixels: &mut [u8], table: &[u8; 256]) {
    for pixel in pixels.chunks_exact_mut(4) {
        for color in &mut pixel[..3] {
            *color = table[usize::from(*color)];
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const fn whole(width: f32, height: f32) -> Limit {
        Limit {
            size: (width, height),
            covers: false,
        }
    }

    const fn covering(width: f32, height: f32) -> Limit {
        Limit {
            size: (width, height),
            covers: true,
        }
    }

    #[test]
    fn shapes() {
        assert_eq!(fit((400.0, 200.0), whole(100.0, 100.0)), (100.0, 50.0));
        assert_eq!(fit((10.0, 20.0), whole(100.0, 100.0)), (50.0, 100.0));
        assert_eq!(fit((400.0, 200.0), covering(100.0, 100.0)), (200.0, 100.0));
        assert_eq!(fit((0.0, 200.0), whole(100.0, 100.0)), (0.0, 200.0));
        assert_eq!(fit_pixels((400, 200), (100, 100), false), (100, 50));
        assert_eq!(fit_pixels((200, 400), (100, 100), true), (100, 200));
        assert_eq!(fit_pixels((0, 4), (100, 100), true), (0, 4));
    }

    #[test]
    fn kept() {
        let screen = (1920, 1080);
        assert_eq!(
            kept_size((400, 200), whole(100.4, 100.0), screen),
            (100, 50)
        );
        assert_eq!(kept_size((40, 20), whole(100.0, 100.0), screen), (40, 20));
        assert_eq!(kept_size((400, 200), whole(0.0, 100.0), screen), (400, 200));
        assert_eq!(kept_size((9000, 1), whole(100.0, 100.0), screen), (9000, 1));
        let large = kept_size((8000, 2000), covering(1920.0, 1080.0), screen);
        assert_eq!(large, (1920, 480));
    }

    #[test]
    fn drawings() {
        let own = (50.0, 25.0);
        assert_eq!(drawing_size(own, None, None), own);
        assert_eq!(drawing_size(own, Some((1.0, 50.0)), None), (100.0, 50.0));
        let limit = Some(whole(200.0, 200.0));
        assert_eq!(drawing_size(own, None, limit), (200.0, 100.0));
        assert_eq!(drawing_size(own, None, Some(whole(20.0, 200.0))), own);
        let screen = (1000, 500);
        assert_eq!(drawing_pixels(own, (0.0, 50.0), None, screen), (100, 50));
        assert_eq!(drawing_pixels(own, (100.0, 0.0), None, screen), (100, 50));
        assert_eq!(
            drawing_pixels(own, (400.0, 200.0), limit, screen),
            (200, 100)
        );
        assert_eq!(
            drawing_pixels(own, (4000.0, 2000.0), None, screen),
            (1000, 500)
        );
    }

    #[test]
    fn rows() {
        let mut pixels: Vec<u8> = (0..24).collect();
        flip(&mut pixels, 2);
        assert_eq!(pixels[..8], [16, 17, 18, 19, 20, 21, 22, 23]);
        assert_eq!(pixels[8..16], [8, 9, 10, 11, 12, 13, 14, 15]);
        flip(&mut pixels, 0);
        assert_eq!(pixels[16], 0);
    }

    fn png(gamma: u32) -> Vec<u8> {
        let mut file = PNG.to_vec();
        file.extend(13_u32.to_be_bytes());
        file.extend(b"IHDR\0\0\0\x01\0\0\0\x01\x08\x06\0\0\0crc.");
        file.extend(4_u32.to_be_bytes());
        file.extend(b"gAMA");
        file.extend(gamma.to_be_bytes());
        file.extend(b"crc.");
        file
    }

    #[test]
    fn gamma() {
        assert!(is_png(&png(1)));
        assert_eq!(png_colors(&png(0)), Colors::AsTheyAre);
        assert_eq!(png_colors(&png(45455)), Colors::AsTheyAre);
        assert_eq!(png_colors(&png(1)), Colors::Unknown);
        assert_eq!(png_colors(&png(100_000)[..40]), Colors::AsTheyAre);
        let Colors::Table(table) = png_colors(&png(100_000)) else {
            panic!("no table");
        };
        assert_eq!((table[0], table[128], table[255]), (0, 186, 255));
        let mut pixel = [128, 0, 255, 128];
        change_colors(&mut pixel, &table);
        assert_eq!(pixel, [186, 0, 255, 128]);
    }
}
