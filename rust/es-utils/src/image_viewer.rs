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

/// Whether a path is a document that the viewer shows page by page: a PDF or a comic book.
pub fn is_document(path: &[u8]) -> bool {
    matches!(lower(extension(path, true)).as_slice(), b".pdf" | b".cbz")
}

/// Whether a document is a comic book.
pub fn is_comic_book(path: &[u8]) -> bool {
    lower(extension(path, true)) == b".cbz"
}

/// The pictures to show, with their place in the list given. `selected`: the place of the one to open, in
/// the list that is kept.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct ShownImages {
    pub places: Vec<usize>,
    pub selected: Option<usize>,
}

pub fn shown_images(
    images: &[&[u8]],
    first: &[u8],
    mut exists: impl FnMut(&[u8]) -> bool,
) -> ShownImages {
    let mut shown = ShownImages::default();
    for (place, path) in images.iter().enumerate() {
        if !exists(path) {
            continue;
        }
        if shown.selected.is_none() && *path == first {
            shown.selected = Some(shown.places.len());
        }
        shown.places.push(place);
    }
    shown
}

/// The zoom of a floating picture: the keys keep what they ask, the wheel and the drag move the picture.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Control {
    pub zooming: f32,
    pub moving: [f32; 2],
}

impl Default for Control {
    fn default() -> Self {
        Self {
            zooming: 0.0,
            moving: [0.0, 0.0],
        }
    }
}

impl Control {
    /// The zoom to add for this frame, if one is asked.
    pub fn zoom_step(&self, delta_ms: i32) -> Option<f32> {
        (self.zooming != 0.0).then_some(self.zooming * (delta_ms as f32 * 0.0015))
    }

    /// The move of the origin for this frame, if one is asked.
    pub fn move_step(&self, delta_ms: i32) -> Option<[f32; 2]> {
        let moving = self.moving[0] != 0.0 || self.moving[1] != 0.0;
        let speed = delta_ms as f32 * 0.0003;
        moving.then_some([self.moving[0] * speed, self.moving[1] * speed])
    }
}

/// What a key does to a zoomable picture.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct KeyInput {
    pub is_down: bool,
    pub locked: bool,
    pub back_or_ok: bool,
    pub page_up: bool,
    pub page_down: bool,
    pub down: bool,
    pub up: bool,
    pub left: bool,
    pub right: bool,
    pub is_hat: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum KeyResult {
    Pass,
    Handled,
    Close,
}

/// Applies a key to the state of the picture. The order is the one of the page: a direction is taken before the next.
pub fn key_input(control: &mut Control, input: &KeyInput) -> KeyResult {
    if input.is_down {
        if !input.locked && input.back_or_ok {
            return KeyResult::Close;
        }
        if input.page_up {
            control.zooming = -1.0;
            return KeyResult::Handled;
        }
        if input.page_down {
            control.zooming = 1.0;
            return KeyResult::Handled;
        }
        if input.down {
            control.moving[1] = 1.0;
            return KeyResult::Handled;
        }
        if input.up {
            control.moving[1] = -1.0;
            return KeyResult::Handled;
        }
        if input.left {
            control.moving[0] = -1.0;
            return KeyResult::Handled;
        }
        if input.right {
            control.moving[0] = 1.0;
            return KeyResult::Handled;
        }
        return KeyResult::Pass;
    }
    if input.is_hat {
        control.moving = [0.0, 0.0];
        return KeyResult::Handled;
    }
    if input.left || input.right {
        control.moving[0] = 0.0;
        return KeyResult::Handled;
    }
    if input.down || input.up {
        control.moving[1] = 0.0;
        return KeyResult::Handled;
    }
    if input.page_down || input.page_up {
        control.zooming = 0.0;
        return KeyResult::Handled;
    }
    KeyResult::Pass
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
    #[test]
    fn documents_and_pictures_to_show() {
        assert!(is_document(b"/roms/book.PDF"));
        assert!(is_document(b"comic.cbz"));
        assert!(!is_document(b"comic.zip"));
        assert!(!is_document(b"/roms/a.pdf/game.nes"));
        assert!(is_comic_book(b"Comic.CBZ"));
        assert!(!is_comic_book(b"manual.pdf"));
        let images: [&[u8]; 4] = [b"a.png", b"b.png", b"c.png", b"d.png"];
        let shown = shown_images(&images, b"c.png", |path| path != b"b.png");
        assert_eq!(shown.places, [0, 2, 3]);
        assert_eq!(shown.selected, Some(1));
        let none = shown_images(&images, b"z.png", |_| true);
        assert_eq!(none.selected, None);
        let empty = shown_images(&images, b"a.png", |_| false);
        assert_eq!(empty.places, Vec::<usize>::new());
        assert_eq!(empty.selected, None);
    }

    #[test]
    fn zoom_controls_follow_keys_and_frames() {
        let mut control = Control::default();
        assert_eq!(control.zoom_step(16), None);
        assert_eq!(control.move_step(16), None);
        let input = KeyInput {
            is_down: true,
            page_up: true,
            ..KeyInput::default()
        };
        assert_eq!(key_input(&mut control, &input), KeyResult::Handled);
        assert_eq!(control.zooming, -1.0);
        assert_eq!(control.zoom_step(1000), Some(-1.5));
        assert_eq!(control.move_step(1000), None);
        assert_eq!(key_input(&mut control, &input), KeyResult::Handled);
        // releases clear the zoom only when pagedown/pageup stops
        let release = KeyInput::default();
        assert_eq!(key_input(&mut control, &release), KeyResult::Pass);
        assert_eq!(control.zooming, -1.0);
        let released = KeyInput {
            page_up: true,
            ..KeyInput::default()
        };
        assert_eq!(key_input(&mut control, &released), KeyResult::Handled);
        assert_eq!(control.zooming, 0.0);

        let right = KeyInput {
            right: true,
            is_down: true,
            ..KeyInput::default()
        };
        assert_eq!(key_input(&mut control, &right), KeyResult::Handled);
        assert_eq!(control.moving, [1.0, 0.0]);
        assert_eq!(control.move_step(1000), Some([0.3, 0.0]));
        let left_release = KeyInput {
            left: true,
            ..KeyInput::default()
        };
        assert_eq!(key_input(&mut control, &left_release), KeyResult::Handled);
        assert_eq!(control.moving, [0.0, 0.0]);
        let hat_release = KeyInput {
            is_hat: true,
            down: true,
            ..KeyInput::default()
        };
        control.moving = [1.0, 1.0];
        assert_eq!(key_input(&mut control, &hat_release), KeyResult::Handled);
        assert_eq!(control.moving, [0.0, 0.0]);

        let locked = KeyInput {
            is_down: true,
            locked: true,
            back_or_ok: true,
            ..KeyInput::default()
        };
        assert_eq!(key_input(&mut control, &locked), KeyResult::Pass);
        let close = KeyInput {
            is_down: true,
            back_or_ok: true,
            ..KeyInput::default()
        };
        assert_eq!(key_input(&mut control, &close), KeyResult::Close);
        // a direction is taken in the order of the page
        let both = KeyInput {
            is_down: true,
            page_down: true,
            down: true,
            ..KeyInput::default()
        };
        assert_eq!(key_input(&mut control, &both), KeyResult::Handled);
        assert_eq!((control.zooming, control.moving[1]), (1.0, 0.0));
    }
}
