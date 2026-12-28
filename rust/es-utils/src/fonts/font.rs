//! A font in one size.

use super::api::{Drawn, Face, Host, Joined};
use super::drawn_text::{DrawnText, Picture};
use super::library::Library;
use crate::frame_probe::Vertex;
use crate::geometry::Rect;
use crate::glyphs::{corners, Atlas, Glyph};
use crate::korean::Korean;
use crate::text_drawing::{self, Alignment, Canvas, Style};
use crate::text_layout::{self, is_arabic, is_joined, Size, Spacing};
use crate::unicode::Codes;
use std::cell::Cell;
use std::collections::hash_map::Entry;
use std::collections::{BTreeMap, HashMap};
use std::mem;
use std::rc::Rc;

/// How a text is written.
#[derive(Clone, Copy)]
pub struct TextStyle {
    pub place: [f32; 2],
    /// The width of the lines, or 0 if they are not aligned
    pub width: f32,
    pub alignment: Alignment,
    /// The height of a line, from the one of the letters
    pub line: f32,
    /// What is added between two letters
    pub letters: f32,
    pub color: u32,
}

/// A picture of letters on the graphics card. Its number changes when the window is made again.
struct Page {
    id: Rc<Cell<u32>>,
    atlas: Atlas,
}

/// An open font, with its file.
struct Open<F> {
    /// Closed before the file is freed
    face: Option<F>,
    file: Rc<[u8]>,
}

#[derive(Clone, Copy)]
struct Letter {
    page: usize,
    /// In its page
    place: (i32, i32),
    shape: Glyph,
    /// The number of its font, and the one it has in it
    face: usize,
    index: u32,
}

/// The place of a letter in `Font::letters`, for those that are used the most.
const COMMON: usize = 255;

pub struct Font<H: Host> {
    library: Rc<Library<H>>,
    path: Vec<u8>,
    size: i32,
    /// The height of the highest letter of ASCII
    height: i32,
    is_loaded: bool,
    faces: HashMap<usize, Open<H::Face>>,
    pages: Vec<Page>,
    letters: Vec<Letter>,
    common: [Option<usize>; COMMON],
    by_code: HashMap<u32, usize>,
    /// Those of the texts whose letters are joined
    by_index: HashMap<(usize, u32), usize>,
}

impl<H: Host> Font<H> {
    /// The letters are drawn when a text needs them.
    pub fn new(library: &Rc<Library<H>>, path: &[u8], size: i32) -> Self {
        let mut font = Self {
            library: Rc::clone(library),
            path: path.to_vec(),
            size,
            height: 0,
            is_loaded: true,
            faces: HashMap::new(),
            pages: Vec::new(),
            letters: Vec::new(),
            common: [None; COMMON],
            by_code: HashMap::new(),
            by_index: HashMap::new(),
        };
        for letter in 32..128 {
            if let Some((_, _, drawn)) = font.draw_letter(letter) {
                font.height = font.height.max(drawn.size.1);
            }
        }
        font.close_faces();
        font
    }

    /// The font 0 is this one, the others are those of ES.
    fn face(&mut self, number: usize) -> Option<&H::Face> {
        let open = match self.faces.entry(number) {
            Entry::Occupied(open) => open.into_mut(),
            Entry::Vacant(place) => {
                let path = match number.checked_sub(1) {
                    None => &self.path[..],
                    Some(other) => *self.library.others().get(other)?,
                };
                let file = self.library.file(path);
                let face = self.library.host.open(&file, self.size);
                place.insert(Open { face, file })
            }
        };
        open.face.as_ref()
    }

    /// The first font that has the letter, and its number in it. The font 0 draws the letters that no font has.
    fn find(&mut self, letter: u32) -> (usize, u32) {
        for number in 0..=self.library.others().len() {
            // The font for Chinese has wrong letters for Korean
            let is_wrong = number == 2 && Korean::new(letter).is_some();
            let index = self.face(number).map_or(0, |face| face.index(letter));
            if index != 0 && !is_wrong {
                return (number, index);
            }
        }
        (0, 0)
    }

    fn draw_letter(&mut self, letter: u32) -> Option<(usize, u32, Drawn)> {
        let (number, index) = self.find(letter);
        let drawn = self.face(number)?.draw(index)?;
        Some((number, index, drawn))
    }

    /// The open fonts take memory: they are closed once a text is written.
    fn close_faces(&mut self) {
        self.faces.clear();
    }

    fn name(&self) -> String {
        String::from_utf8_lossy(&self.path).into_owned()
    }

    /// Finds the place of a letter, in a new page if the last one is full.
    fn place(&mut self, size: (i32, i32)) -> Option<(usize, (i32, i32))> {
        let last = self.pages.last_mut();
        if let Some(place) = last.and_then(|page| page.atlas.place(size)) {
            return Some((self.pages.len() - 1, place));
        }
        let side = Atlas::side(self.size, size);
        let mut atlas = Atlas {
            width: side,
            height: side,
            ..Atlas::default()
        };
        // None: the letter is larger than a page
        let place = atlas.place(size)?;
        let id = Rc::new(Cell::new(self.create(side)));
        self.pages.push(Page { id, atlas });
        Some((self.pages.len() - 1, place))
    }

    fn create(&self, side: i32) -> u32 {
        let host = &self.library.host;
        let id = host.create(side);
        if id == 0 {
            host.error(&format!("Font: failed to create texture {side}x{side}"));
        }
        id
    }

    /// Puts a letter in a page.
    fn add(&mut self, drawn: &Drawn, face: usize, index: u32) -> Option<usize> {
        let (page, place) = self.place(drawn.size)?;
        let atlas = self.pages[page].atlas;
        let (width, height) = (atlas.width as f32, atlas.height as f32);
        let size = [drawn.size.0 as f32, drawn.size.1 as f32];
        let shape = Glyph {
            place: [
                place.0 as f32 / width,
                place.1 as f32 / height,
                size[0] / width,
                size[1] / height,
            ],
            size,
            bearing: drawn.bearing,
            advance: drawn.advance,
        };
        self.letters.push(Letter {
            page,
            place,
            shape,
            face,
            index,
        });
        self.send(page, place, drawn);
        Some(self.letters.len() - 1)
    }

    /// Sends the pixels of a letter to the card.
    fn send(&self, page: usize, place: (i32, i32), drawn: &Drawn) {
        let (width, height) = drawn.size;
        if width > 0 && height > 0 {
            let id = self.pages[page].id.get();
            let host = &self.library.host;
            host.update(id, place, drawn.size, &drawn.pixels);
        }
    }

    fn letter(&mut self, code: u32) -> Option<Letter> {
        let common = usize::try_from(code).ok().filter(|code| *code < COMMON);
        let known = match common {
            Some(code) => self.common[code],
            None => self.by_code.get(&code).copied(),
        };
        if let Some(known) = known {
            return Some(self.letters[known]);
        }

        let added = match self.draw_letter(code) {
            Some((face, index, drawn)) => self.add(&drawn, face, index),
            None => None,
        };
        let Some(added) = added else {
            let (name, size) = (self.name(), self.size);
            let text =
                format!("Could not find glyph for character {code} for font {name}, size {size}!");
            self.library.host.error(&text);
            return None;
        };
        match common {
            Some(code) => self.common[code] = Some(added),
            None => _ = self.by_code.insert(code, added),
        }
        Some(self.letters[added])
    }

    /// A letter from its number in a font.
    fn joined_letter(&mut self, face: usize, index: u32) -> Option<Letter> {
        if let Some(known) = self.by_index.get(&(face, index)) {
            return Some(self.letters[*known]);
        }
        let Some(drawn) = self.face(face)?.draw(index) else {
            let text = format!(
                "Could not load shaped glyph {index} for font {}",
                self.name()
            );
            self.library.host.error(&text);
            return None;
        };
        let added = self.add(&drawn, face, index)?;
        self.by_index.insert((face, index), added);
        Some(self.letters[added])
    }

    /// Leaves the memory of the card, before the window is closed. Returns false if it already did.
    pub fn unload(&mut self) -> bool {
        if !self.is_loaded {
            return false;
        }
        for page in &self.pages {
            let id = page.id.replace(0);
            if id != 0 {
                self.library.host.destroy(id);
            }
        }
        self.close_faces();
        self.is_loaded = false;
        true
    }

    /// Draws all its letters again, in a new window.
    pub fn reload(&mut self) {
        if self.is_loaded {
            return;
        }
        self.library.host.bind(0);
        for page in &self.pages {
            page.id.set(self.create(page.atlas.width));
        }
        for number in 0..self.letters.len() {
            let letter = self.letters[number];
            let drawn = self.face(letter.face).and_then(|f| f.draw(letter.index));
            if let Some(drawn) = drawn {
                self.send(letter.page, letter.place, &drawn);
            }
        }
        self.close_faces();
        self.library.host.bind(0);
        self.is_loaded = true;
    }

    /// What it takes on the card, and its open files.
    pub fn memory(&self) -> usize {
        let page = |page: &Page| {
            let pixels = page.atlas.width * page.atlas.height * 4;
            let is_there = page.id.get() != 0;
            usize::try_from(pixels).map_or(0, |pixels| if is_there { pixels } else { 0 })
        };
        let pages: usize = self.pages.iter().map(page).sum();
        let files: usize = self.faces.values().map(|open| open.file.len()).sum();
        pages + files
    }

    /// The height of a line.
    pub fn line(&self, spacing: f32) -> f32 {
        self.height as f32 * spacing
    }

    /// The height of a large letter.
    pub fn letter_height(&mut self) -> f32 {
        let letter = self.letter('S' as u32);
        letter.map_or(self.size as f32, |letter| letter.shape.size[1])
    }

    /// The height of the letters above the line they are written on.
    fn top(&mut self) -> f32 {
        let letter = self.letter('S' as u32);
        letter.map_or(35.0, |letter| letter.shape.bearing[1])
    }

    fn spacing(&self, line: f32, letters: f32) -> Spacing {
        Spacing {
            letters,
            line: self.line(line),
        }
    }

    /// `line` is the height of a line, from the one of the letters, and `letters` what is added between two letters.
    pub fn text_size(&mut self, text: &[u8], line: f32, letters: f32) -> Size {
        let spacing = self.spacing(line, letters);
        if self.is_joined(text) {
            return self.joined_size(text, spacing);
        }
        text_layout::size(text, spacing, self)
    }

    /// The text with a new line wherever it has to be cut.
    pub fn wrap(&mut self, text: &[u8], width: f32, letters: f32) -> Vec<u8> {
        text_layout::wrap(text, width, letters, self)
    }

    /// Where a cursor of the text is, once its lines are cut.
    pub fn cursor_place(
        &mut self,
        text: &[u8],
        cursor: usize,
        width: f32,
        spacing: (f32, f32),
    ) -> Size {
        let spacing = self.spacing(spacing.0, spacing.1);
        text_layout::cursor_place(text, cursor, width, spacing, self)
    }

    /// Writes a text, that can then be drawn many times.
    pub fn write(&mut self, text: &[u8], style: &TextStyle) -> DrawnText<H> {
        let drawn = if self.is_joined(text) {
            self.write_joined(text, style)
        } else {
            self.write_letters(text, style)
        };
        self.close_faces();
        drawn
    }

    fn write_letters(&mut self, text: &[u8], style: &TextStyle) -> DrawnText<H> {
        let turned = self.library.host.turn_from_right(text);
        let text = turned.as_deref().unwrap_or(text);
        let look = Style {
            place: style.place,
            width: style.width,
            alignment: style.alignment,
            top: self.top(),
            column_gap: self.library.host.screen_width() as f32 * 0.01,
            color: style.color.swap_bytes(),
            spacing: self.spacing(style.line, style.letters),
        };
        let mut writing = Writing {
            letters: style.letters,
            color: picture_color(style.color),
            last: None,
            pages: BTreeMap::new(),
            picture: None,
            pictures: Vec::new(),
            font: self,
        };
        text_drawing::draw(text, &look, &mut writing);
        let (pages, pictures) = (mem::take(&mut writing.pages), writing.pictures);
        let size = self.text_size(text, style.line, style.letters);
        self.finish(pages, pictures, size)
    }

    fn finish(
        &self,
        pages: BTreeMap<usize, Vec<Vertex>>,
        pictures: Vec<Picture<H>>,
        size: Size,
    ) -> DrawnText<H> {
        let pages = pages.into_iter();
        let letters = pages.map(|(page, letters)| (Rc::clone(&self.pages[page].id), letters));
        DrawnText::new(&self.library, letters.collect(), pictures, size)
    }

    fn is_joined(&self, text: &[u8]) -> bool {
        let library = &self.library;
        library.host.can_join() && is_joined(text, |letter| library.is_picture(letter))
    }

    /// The letters of a line of Arabic, and the number of their font. None if there is nothing to write.
    fn join(&mut self, line: &[u8]) -> Option<(usize, Vec<Joined>)> {
        let letter = Codes::new(line).find(|letter| is_arabic(*letter))?;
        let (face, _) = self.find(letter);
        let joined = self.face(face)?.join(line)?;
        Some((face, joined))
    }

    fn joined_size(&mut self, text: &[u8], spacing: Spacing) -> Size {
        let mut size = Size {
            width: 0.0,
            height: 0.0,
        };
        for line in text.split(|byte| *byte == b'\n') {
            size.height += spacing.line;
            if let Some((_, joined)) = self.join(line) {
                size.width = size.width.max(joined_width(&joined, spacing.letters));
            }
        }
        size
    }

    fn write_joined(&mut self, text: &[u8], style: &TextStyle) -> DrawnText<H> {
        let spacing = self.spacing(style.line, style.letters);
        let is_rounded = !self.library.host.is_between_pixels();
        let color = style.color.swap_bytes();
        let mut y = style.place[1] + (spacing.line + self.top()) / 2.0;
        let mut pages: BTreeMap<usize, Vec<Vertex>> = BTreeMap::new();
        for line in text.split(|byte| *byte == b'\n') {
            if let Some((face, joined)) = self.join(line) {
                let width = joined_width(&joined, style.letters);
                let mut x = style.place[0]
                    + match style.alignment {
                        _ if style.width <= 0.0 => 0.0,
                        Alignment::Center => (style.width - width) / 2.0,
                        Alignment::Right => style.width - width,
                        _ => 0.0,
                    };
                for next in joined {
                    let Some(letter) = self.joined_letter(face, next.index) else {
                        continue;
                    };
                    let left = x + next.offset[0] + letter.shape.bearing[0];
                    let top = y - next.offset[1] - letter.shape.bearing[1];
                    let corners = corners(&letter.shape, left, top, color, is_rounded);
                    pages.entry(letter.page).or_default().extend(corners);
                    x += next.advance + style.letters;
                }
            }
            y += spacing.line;
        }
        let size = self.joined_size(text, spacing);
        self.finish(pages, Vec::new(), size)
    }
}

fn joined_width(letters: &[Joined], space: f32) -> f32 {
    let add = |width: f32, letter: &Joined| width + (letter.advance + space);
    letters.iter().fold(0.0, add)
}

/// The pictures are white: only the opacity of the text changes them.
pub(super) fn picture_color(color: u32) -> u32 {
    (0xFFFF_FF00 | (color & 0xFF)).swap_bytes()
}

impl<H: Host> text_layout::Font for Font<H> {
    fn advance(&mut self, letter: u32) -> Option<f32> {
        self.letter(letter).map(|letter| letter.shape.advance)
    }

    fn is_picture(&mut self, letter: u32) -> bool {
        self.library.is_picture(letter)
    }
}

impl<H: Host> Drop for Font<H> {
    fn drop(&mut self) {
        self.unload();
    }
}

/// A text that is being written.
struct Writing<'a, H: Host> {
    font: &'a mut Font<H>,
    letters: f32,
    /// The one of the pictures
    color: u32,
    last: Option<Letter>,
    pages: BTreeMap<usize, Vec<Vertex>>,
    picture: Option<H::Picture>,
    pictures: Vec<Picture<H>>,
}

impl<H: Host> text_layout::Font for Writing<'_, H> {
    fn advance(&mut self, letter: u32) -> Option<f32> {
        self.font.advance(letter)
    }

    fn is_picture(&mut self, letter: u32) -> bool {
        self.font.is_picture(letter)
    }
}

impl<H: Host> Canvas for Writing<'_, H> {
    fn glyph(&mut self, letter: u32, follows: bool) -> Option<(Glyph, f32)> {
        let letter = self.font.letter(letter)?;
        let last = self.last.replace(letter).filter(|last| {
            follows && last.face == letter.face && last.index != 0 && letter.index != 0
        });
        let kerning = last.and_then(|last| {
            let face = self.font.face(letter.face)?;
            Some(face.kerning(last.index, letter.index))
        });
        Some((letter.shape, kerning.unwrap_or(0.0)))
    }

    fn picture(&mut self, letter: u32) -> Option<(f32, f32)> {
        let (picture, size) = self.font.library.picture(letter)?;
        self.picture = Some(picture);
        Some(size)
    }

    fn line_width(&mut self, line: &[u8]) -> f32 {
        self.font.text_size(line, 1.5, self.letters).width
    }

    fn add_letter(&mut self, corners: &[Vertex; 6]) {
        if let Some(letter) = self.last {
            self.pages.entry(letter.page).or_default().extend(corners);
        }
    }

    fn add_picture(&mut self, area: Rect) {
        let (left, top) = (area.x as f32, area.y as f32);
        let (right, bottom) = (left + area.width as f32, top + area.height as f32);
        let corner = |x: f32, y: f32, u: f32, v: f32| Vertex {
            place: [x, y, u, v],
            color: self.color,
            saturation: 1.0,
            corner_radius: 0.0,
            shader: std::ptr::null(),
        };
        let corners = [
            corner(left, bottom, 0.0, 0.0),
            corner(left, top, 0.0, 1.0),
            corner(right, bottom, 1.0, 0.0),
            corner(right, top, 1.0, 1.0),
        ];
        let picture = self.picture.take();
        self.pictures.extend(picture.map(|p| (p, corners)));
    }
}

#[cfg(test)]
#[path = "tests.rs"]
mod tests;
