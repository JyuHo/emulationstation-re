//! The pictures shown on the whole screen: their zoom and their moves, the pages of the PDF and of the comic books.

use crate::animation::ease_out_cubic;
use crate::case::lower;
use crate::path::{extension, file_name, stays_in_folder};

/// What is seen of a picture.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Zoom {
    pub scale: f32,
    /// The part of the picture that is in the middle of the screen, from 0 to 1
    pub origin: [f32; 2],
}

impl Zoom {
    /// As wide as the screen, from the top of the picture. If it is not high enough, as high as the screen.
    pub fn filling(self, size: [f32; 2], screen: [f32; 2]) -> Self {
        let scale = screen[0] / size[0];
        let height = size[1] * scale;
        if height > screen[1] {
            Self {
                scale,
                origin: [0.5, screen[1] / height / 2.0],
            }
        } else {
            Self {
                scale: screen[1] / size[1],
                ..self
            }
        }
    }

    /// Between two zooms, `time` goes from 0 to 1.
    pub fn towards(self, end: Self, time: f32) -> Self {
        let done = ease_out_cubic(time);
        let mix = |from: f32, to: f32| from * (1.0 - done) + to * done;
        Self {
            scale: mix(self.scale, end.scale),
            origin: [
                mix(self.origin[0], end.origin[0]),
                mix(self.origin[1], end.origin[1]),
            ],
        }
    }

    pub fn grow(&mut self, difference: f32) {
        self.scale = (self.scale + difference).max(0.01);
    }

    /// Follows the mouse, that moved by this number of pixels.
    pub fn drag(&mut self, size: [f32; 2], pixels: [i32; 2]) {
        if size.contains(&0.0) {
            return;
        }
        for ((origin, size), pixels) in self.origin.iter_mut().zip(size).zip(pixels) {
            *origin += pixels as f32 / (size * self.scale);
        }
    }
}

/// The places of the pages in the files of a comic book, in the order in which they are read.
pub fn pages(files: &[&[u8]]) -> Vec<usize> {
    let is_page = |name: &[u8]| {
        let kind = extension(name, false).to_ascii_lowercase();
        let is_picture = matches!(kind.as_slice(), b"jpg" | b"jpeg" | b"png" | b"webp");
        // macOS adds a folder __MACOSX, with files that have the names of the pages
        is_picture && !name.starts_with(b"__") && stays_in_folder(name)
    };
    let mut pages: Vec<_> = (0..files.len())
        .filter(|page| is_page(files[*page]))
        .collect();
    pages.sort_by_cached_key(|page| lower(files[*page]));
    pages
}

/// From the lines of `pdfinfo`, 0 if they do not tell it.
pub fn pdf_page_count(lines: &[&[u8]]) -> usize {
    let count = |line: &&[u8]| {
        let value = line.strip_prefix(b"Pages:")?;
        std::str::from_utf8(value).ok()?.trim().parse().ok()
    };
    lines.iter().find_map(count).unwrap_or(0)
}

/// The arguments of `pdftoppm`, that makes one picture of a page, and the path of this picture.
pub fn pdf_page(pdf: &[u8], folder: &[u8], page: usize, dpi: u32) -> (Vec<Vec<u8>>, Vec<u8>) {
    let name = format!("-{dpi}-{page:08}-pdf");
    let target = [folder, b"/", file_name(pdf), name.as_bytes()].concat();
    let page = page.to_string();
    let options = [
        "-jpeg",
        "-r",
        &dpi.to_string(),
        "-cropbox",
        "-singlefile",
        "-f",
        &page,
        "-l",
        &page,
    ];
    let mut arguments: Vec<_> = options.map(|option| option.as_bytes().to_vec()).into();
    arguments.extend([pdf.to_vec(), target.clone()]);
    (arguments, [&target, b".jpg".as_slice()].concat())
}

#[cfg(test)]
mod tests {
    use super::*;

    const START: Zoom = Zoom {
        scale: 1.0,
        origin: [0.5, 0.5],
    };

    #[test]
    fn opening() {
        let high = START.filling([100.0, 400.0], [200.0, 100.0]);
        assert_eq!(
            high,
            Zoom {
                scale: 2.0,
                origin: [0.5, 0.0625]
            }
        );
        let wide = START.filling([100.0, 10.0], [200.0, 100.0]);
        assert_eq!(
            wide,
            Zoom {
                scale: 10.0,
                ..START
            }
        );
        assert_eq!(START.towards(high, 0.0), START);
        assert_eq!(START.towards(high, 1.0), high);
    }

    #[test]
    fn moves() {
        let mut zoom = START;
        zoom.grow(-5.0);
        assert_eq!(zoom.scale, 0.01);
        zoom.grow(1.99);
        zoom.drag([100.0, 50.0], [20, -10]);
        assert_eq!(zoom.origin, [0.6, 0.4]);
        zoom.drag([0.0, 50.0], [20, -10]);
        assert_eq!(zoom.origin, [0.6, 0.4]);
    }

    #[test]
    fn pdf() {
        let lines: [&[u8]; 3] = [b"Title: Pages: 3", b"Pages:          12", b"Pages: 4"];
        assert_eq!(pdf_page_count(&lines), 12);
        assert_eq!(pdf_page_count(&[b"Pages: many"]), 0);

        let (arguments, picture) = pdf_page(b"/roms/a b.pdf", b"/tmp/pdf", 3, 125);
        assert_eq!(picture, b"/tmp/pdf/a b.pdf-125-00000003-pdf.jpg");
        assert_eq!(arguments[arguments.len() - 2], b"/roms/a b.pdf");
        assert_eq!(
            arguments.last().unwrap(),
            b"/tmp/pdf/a b.pdf-125-00000003-pdf"
        );
    }

    #[test]
    fn comic_book() {
        let files: [&[u8]; 7] = [
            b"b/2.JPG",
            b"B/1.png",
            b"__MACOSX/1.jpg",
            b"../0.jpg",
            b"notes.txt",
            b"b/",
            b"a.jpeg",
        ];
        assert_eq!(pages(&files), [6, 1, 0]);
    }
}
