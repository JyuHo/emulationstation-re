//! What the pictures take in memory, which ones leave it when there are too many, and what they are read from.

use crate::numbers::to_integer;
use crate::path::{extension, media, Media};
use crate::pictures::Pair;
use crate::{case, textures};

/// A picture, as far as its memory is concerned.
#[derive(Clone, Copy, Debug)]
pub struct Stored {
    pub size: Pair<i32>,
    /// In the memory of ES, then in the one of the graphics card
    pub has_pixels: bool,
    pub is_on_card: bool,
    /// On the card, with its copies that are 2, 4, 8... times smaller
    pub has_smaller_copies: bool,
    /// It would have them on the card, see `needs_smaller_copies`
    pub needs_smaller_copies: bool,
}

/// `MemoryUsageType` of C++.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Memory {
    Used,
    Card,
    Pixels,
    /// What it takes on the card, even if it is not there
    Expected,
}

/// Whether a picture has smaller copies on the card: they are better and faster when a large one is shown small, but take
/// a third more. Not for what changes at each frame, such as a video. `is_kept`: it is read from a file and shown smooth, once.
pub fn needs_smaller_copies(path: &[u8], size: Pair<i32>, is_kept: bool) -> bool {
    is_kept && media(path) != Media::Video && (size.0 >= 256 || size.1 >= 256)
}

pub fn used(picture: &Stored, memory: Memory) -> usize {
    let pixels = || textures::bytes(picture.size, false);
    let card = || textures::bytes(picture.size, picture.has_smaller_copies);
    match memory {
        Memory::Expected => textures::bytes(
            picture.size,
            picture.has_smaller_copies || picture.needs_smaller_copies,
        ),
        Memory::Used | Memory::Card if picture.is_on_card => card(),
        Memory::Used | Memory::Pixels if picture.has_pixels => pixels(),
        _ => 0,
    }
}

/// The pictures to remove from memory, among those that can be read again, to go back to `limit`. They are given from
/// the last one that was shown, each with its size or 0 if it has to stay: the ones not shown for long leave first.
pub fn to_release(sizes: &[usize], mut total: usize, limit: usize) -> Vec<usize> {
    let mut released = Vec::new();
    if total < limit {
        return released;
    }
    for (index, size) in sizes
        .iter()
        .enumerate()
        .rev()
        .filter(|(_, size)| **size > 0)
    {
        released.push(index);
        total = total.saturating_sub(*size);
        if total <= limit {
            break;
        }
    }
    released
}

/// What a picture is read from.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Picture,
    Drawing,
    /// The first page of a `.cbz` or of a `.pdf`
    Comic,
    Document,
    /// One of its frames
    Video,
}

/// The kind of a file, the length of its path, and the number of the picture in it, after a comma: `game.ico,2`.
pub fn source(path: &[u8]) -> (Kind, usize, i32) {
    let end = extension(path, false).to_ascii_lowercase();
    let kind = match end.as_slice() {
        b"cbz" => Kind::Comic,
        b"pdf" => Kind::Document,
        b"svg" => Kind::Drawing,
        _ if media(path) == Media::Video => Kind::Video,
        _ => Kind::Picture,
    };
    match path.iter().rposition(|byte| *byte == b',') {
        Some(comma) if end.contains(&b',') => (kind, comma, to_integer(&path[comma + 1..])),
        _ => (kind, path.len(), -1),
    }
}

/// The first page of a comic, among the names of the files in its archive.
pub fn cover(names: &[&[u8]]) -> Option<usize> {
    // Those that start with "__" are of macOS
    let is_page = |name: &[u8]| {
        extension(name, false).eq_ignore_ascii_case(b"jpg") && !name.starts_with(b"__")
    };
    (0..names.len())
        .filter(|index| is_page(names[*index]))
        .min_by_key(|index| case::lower(names[*index]))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn copies() {
        assert!(needs_smaller_copies(b"a.png", (256, 10), true));
        assert!(!needs_smaller_copies(b"a.png", (255, 255), true));
        assert!(!needs_smaller_copies(b"a.png", (300, 300), false));
        assert!(!needs_smaller_copies(b"a.MP4", (300, 300), true));
    }

    #[test]
    fn memory() {
        let mut picture = Stored {
            size: (2, 2),
            has_pixels: true,
            is_on_card: false,
            has_smaller_copies: false,
            needs_smaller_copies: true,
        };
        let all = |picture: &Stored| {
            [Memory::Used, Memory::Card, Memory::Pixels, Memory::Expected]
                .map(|memory| used(picture, memory))
        };
        assert_eq!(all(&picture), [16, 0, 16, 20]);
        picture.is_on_card = true;
        picture.has_smaller_copies = true;
        assert_eq!(all(&picture), [20, 20, 16, 20]);
        picture.has_pixels = false;
        assert_eq!(all(&picture), [20, 20, 0, 20]);
    }

    #[test]
    fn release() {
        assert_eq!(to_release(&[5, 5, 5], 15, 16), []);
        assert_eq!(to_release(&[5, 0, 5], 15, 10), [2]);
        assert_eq!(to_release(&[5, 0, 5, 0], 20, 14), [2, 0]);
        assert_eq!(to_release(&[5, 5], 100, 1), [1, 0]);
        assert_eq!(to_release(&[5, 5], 10, 10), [1]);
    }

    #[test]
    fn sources() {
        assert_eq!(source(b"a/b.PNG"), (Kind::Picture, 7, -1));
        assert_eq!(source(b"a.ico,2"), (Kind::Picture, 5, 2));
        assert_eq!(source(b"a,1/b.ico"), (Kind::Picture, 9, -1));
        assert_eq!(source(b"a.Svg"), (Kind::Drawing, 5, -1));
        assert_eq!(source(b"a.cbz").0, Kind::Comic);
        assert_eq!(source(b"a.pdf").0, Kind::Document);
        assert_eq!(source(b"a.webm").0, Kind::Video);
        assert_eq!(source(b""), (Kind::Picture, 0, -1));
    }

    #[test]
    fn covers() {
        let names: [&[u8]; 5] = [b"__a.jpg", b"b2.jpg", b"B1.JPG", b"a.png", b"c.jpg"];
        assert_eq!(cover(&names), Some(2));
        assert_eq!(cover(&names[3..4]), None);
    }
}
