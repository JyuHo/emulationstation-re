use crate::fonts::api::{Drawn, Face, Host, Joined, Look};
use crate::fonts::{DrawnText, Font, Glow, Library, TextStyle};
use crate::frame_probe::Vertex;
use crate::geometry::Transform;
use crate::text_drawing::Alignment;
use std::cell::{Cell, RefCell};
use std::rc::Rc;

/// Writes what the card is asked. The fonts of ES have the letters whose number is a multiple of theirs.
#[derive(Default)]
struct Fake {
    lines: RefCell<Vec<String>>,
    pages: Cell<u32>,
    is_full: Cell<bool>,
}

struct Square(u32);

impl Face for Square {
    fn index(&self, letter: u32) -> u32 {
        if letter % self.0 == 0 {
            letter
        } else {
            0
        }
    }

    fn draw(&self, index: u32) -> Option<Drawn> {
        let height = if index == 0 { 4 } else { 10 };
        Some(Drawn {
            size: (8, height),
            bearing: [0.0, 10.0],
            advance: 10.0,
            pixels: vec![1; 80],
        })
    }

    fn kerning(&self, before: u32, _: u32) -> f32 {
        if before == 'V' as u32 {
            -2.0
        } else {
            0.0
        }
    }

    fn join(&self, line: &[u8]) -> Option<Vec<Joined>> {
        let letter = Joined {
            index: 7,
            advance: 5.0,
            offset: [0.0; 2],
        };
        Some(vec![letter; line.len() / 2])
    }
}

impl Host for Fake {
    type Face = Square;
    type Picture = String;

    fn open(&self, file: &[u8], _: i32) -> Option<Square> {
        match file {
            b":/font.ttf" => Some(Square(1)),
            b":/even.ttf" => Some(Square(2)),
            b":/Rubik-Regular.ttf" => Some(Square(3)),
            _ => None,
        }
    }

    fn can_join(&self) -> bool {
        true
    }

    fn turn_from_right(&self, _: &[u8]) -> Option<Vec<u8>> {
        None
    }

    fn read(&self, path: &[u8]) -> Vec<u8> {
        path.to_vec()
    }

    fn has_file(&self, _: &[u8]) -> bool {
        true
    }

    fn folders(&self) -> Vec<Vec<u8>> {
        Vec::new()
    }

    fn picture(&self, path: &[u8]) -> Option<(String, (f32, f32))> {
        Some((String::from_utf8_lossy(path).into_owned(), (20.0, 10.0)))
    }

    fn screen_width(&self) -> i32 {
        100
    }

    fn is_between_pixels(&self) -> bool {
        false
    }

    fn error(&self, text: &str) {
        self.add(text.to_owned());
    }

    fn create(&self, side: i32) -> u32 {
        if self.is_full.get() {
            return 0;
        }
        self.pages.set(self.pages.get() + 1);
        self.add(format!("page {side}"));
        self.pages.get()
    }

    fn update(&self, id: u32, place: (i32, i32), _: (i32, i32), _: &[u8]) {
        self.add(format!("letter in {id} at {}", place.0));
    }

    fn destroy(&self, id: u32) {
        self.add(format!("destroy {id}"));
    }

    fn bind(&self, _: u32) {}

    fn set_matrix(&self, matrix: &Transform) {
        self.add(format!("matrix {} {}", matrix.0[12], matrix.0[13]));
    }

    fn draw(&self, letters: &mut [Vertex], look: Look, _: bool) {
        let places: Vec<f32> = letters.iter().step_by(6).map(|v| v.place[0]).collect();
        let look = match look {
            Look::Outline(width, color) => format!(" around {width} {color:x}"),
            _ => String::new(),
        };
        self.add(format!("draw {places:?}{look}"));
    }

    fn draw_picture(&self, picture: &String, _: &mut [Vertex; 4]) {
        self.add(format!("picture {picture}"));
    }
}

impl Fake {
    fn add(&self, line: String) {
        self.lines.borrow_mut().push(line);
    }
}

fn font(path: &str) -> (Rc<Library<Fake>>, Font<Fake>) {
    let library = Library::new(Fake::default());
    let font = Font::new(&library, path.as_bytes(), 20);
    (library, font)
}

fn lines(library: &Library<Fake>) -> Vec<String> {
    library.host.lines.take()
}

fn write(font: &mut Font<Fake>, text: &str) -> DrawnText<Fake> {
    let style = TextStyle {
        place: [0.0; 2],
        width: 0.0,
        alignment: Alignment::Left,
        line: 1.0,
        letters: 0.0,
        color: 0xFF,
    };
    font.write(text.as_bytes(), &style)
}

fn drawn(library: &Library<Fake>, text: &mut DrawnText<Fake>) -> Vec<String> {
    lines(library);
    text.draw(std::ptr::null(), true);
    lines(library)
}

#[test]
fn draws_each_letter_once() {
    let (library, mut font) = font(":/font.ttf");
    assert!(lines(&library).is_empty(), "nothing before the first text");
    let mut text = write(&mut font, "SAS");
    let letters = ["page 120", "letter in 1 at 0", "letter in 1 at 14"];
    assert_eq!(lines(&library), letters);
    assert_eq!(drawn(&library, &mut text), ["draw [0.0, 10.0, 20.0]"]);
    assert_eq!((text.size.width, text.size.height), (30.0, 10.0));
}

#[test]
fn brings_letters_closer() {
    let (library, mut font) = font(":/font.ttf");
    let mut text = write(&mut font, "VAV\nA");
    let places = ["draw [0.0, 8.0, 18.0, 0.0]"];
    assert_eq!(drawn(&library, &mut text), places);
}

#[test]
fn looks_for_a_letter_in_the_other_fonts() {
    let (_, mut font) = font(":/even.ttf");
    assert_eq!(font.find(4), (0, 4));
    assert_eq!(font.find(9), (5, 9));
    assert_eq!(font.find(5), (0, 0), "no font has it");
    assert_eq!(font.line(1.0), 10.0);
}

#[test]
fn a_font_that_cannot_be_opened_has_no_letter() {
    let (library, mut font) = font(":/nothing.ttf");
    assert_eq!(font.text_size(b"A", 1.5, 0.0).width, 0.0);
    assert!(lines(&library)[0].contains(":/nothing.ttf, size 20"));
    assert_eq!(font.text_size(b"B", 1.5, 0.0).width, 10.0, "in Rubik");
}

#[test]
fn joins_the_letters_of_arabic() {
    let (library, mut font) = font(":/font.ttf");
    let mut text = write(&mut font, "\u{645}\u{645}\n\n\u{645}");
    assert_eq!((text.size.width, text.size.height), (10.0, 30.0));
    assert_eq!(drawn(&library, &mut text), ["draw [0.0, 5.0, 0.0]"]);
}

#[test]
fn draws_the_pictures_of_the_theme() {
    let (library, mut font) = font(":/font.ttf");
    library.find_pictures();
    let mut text = write(&mut font, "\u{f307}A");
    let lines = drawn(&library, &mut text);
    assert_eq!(lines[1], "picture :/flags/fr.png");
    text.draw(std::ptr::null(), false);
    assert_eq!(library.host.lines.take().len(), 1, "only the letters");
}

#[test]
fn leaves_the_card_and_comes_back() {
    let (library, mut font) = font(":/font.ttf");
    let mut text = write(&mut font, "S");
    assert!(font.memory() > 0);
    lines(&library);
    assert!(font.unload() && !font.unload());
    assert_eq!(lines(&library), ["destroy 1"]);
    assert_eq!(font.memory(), 0);
    assert!(drawn(&library, &mut text).is_empty());

    font.reload();
    assert_eq!(lines(&library), ["page 120", "letter in 2 at 0"]);
    assert_eq!(drawn(&library, &mut text).len(), 1);
    drop(font);
    assert!(drawn(&library, &mut text).is_empty(), "its font is closed");
}

#[test]
fn a_card_that_is_full_draws_nothing() {
    let (library, mut font) = font(":/font.ttf");
    library.host.is_full.set(true);
    let mut text = write(&mut font, "S");
    assert!(lines(&library)[0].contains("120x120"));
    assert!(drawn(&library, &mut text).is_empty());
}

#[test]
fn a_letter_larger_than_a_page_is_not_there() {
    let (library, mut font) = font(":/font.ttf");
    let drawn = Drawn {
        size: (1100, 10),
        ..Drawn::default()
    };
    assert_eq!(font.add(&drawn, 0, 1), None);
    assert!(lines(&library).is_empty());
}

#[test]
fn draws_what_is_behind_the_text() {
    let (library, mut font) = font(":/font.ttf");
    let mut text = write(&mut font, "S");
    lines(&library);
    let mut glow = Glow {
        size: 9,
        color: 0x1122_33FF,
        offset: [0.0; 2],
        opacity: 128,
    };
    let place = Transform([
        1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 5.0, 6.0, 0.0, 1.0,
    ]);
    text.draw_at(&place, &glow, std::ptr::null());
    let around = "draw [0.0] around 6 11223380";
    let expected = ["matrix 5 6", around, "matrix 5 6", "draw [0.0]"];
    assert_eq!(lines(&library), expected);

    glow.offset = [2.0, 3.0];
    text.draw_at(&place, &glow, std::ptr::null());
    let shadow = "draw [0.0] around 0 11223380";
    assert_eq!(lines(&library)[..2], ["matrix 7 9", shadow]);

    glow.color = 0;
    text.draw_at(&place, &glow, std::ptr::null());
    assert_eq!(lines(&library), ["matrix 5 6", "draw [0.0]"]);
}
