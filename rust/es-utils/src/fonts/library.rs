//! What all the fonts share: their files, the fonts for the letters that they do not have, and the pictures that the
//! theme draws instead of some letters.

use super::api::Host;
use crate::disk;
use crate::numbers::from_hex;
use crate::path::{combine, extension, stem};
use std::cell::{OnceCell, RefCell};
use std::collections::HashMap;
use std::rc::Rc;

/// Looked at in this order.
const OTHERS: [&[u8]; 5] = [
    b":/fontawesome-webfont.ttf",
    b":/DroidSansFallbackFull.ttf", // Japanese, Chinese
    b":/PyeojinGothic-Medium.ttf",  // Korean
    b":/Vazirmatn-Regular.ttf",     // Arabic
    b":/Rubik-Regular.ttf",         // Hebrew
];

/// The flags, from the letter `0xF300`.
const FLAGS: [&str; 21] = [
    "au", "br", "ca", "cn", "de", "es", "eu", "fr", "gr", "in", "it", "jp", "kr", "nl", "no", "pt",
    "ru", "sw", "uk", "us", "wr",
];

pub struct Library<H: Host> {
    pub host: H,
    files: RefCell<HashMap<Vec<u8>, Rc<[u8]>>>,
    others: OnceCell<Vec<&'static [u8]>>,
    pictures: RefCell<HashMap<u32, Vec<u8>>>,
}

impl<H: Host> Library<H> {
    /// There is no picture until `find_pictures`.
    pub fn new(host: H) -> Rc<Self> {
        Rc::new(Self {
            host,
            files: RefCell::default(),
            others: OnceCell::new(),
            pictures: RefCell::default(),
        })
    }

    /// The fonts of ES for the letters that a font does not have.
    pub(super) fn others(&self) -> &[&'static [u8]] {
        self.others.get_or_init(|| {
            let mut others = OTHERS.to_vec();
            others.retain(|path| self.host.has_file(path));
            others
        })
    }

    /// The content of a font.
    pub(super) fn file(&self, path: &[u8]) -> Rc<[u8]> {
        // They are kept where there is enough memory
        let is_kept = cfg!(target_arch = "x86_64");
        if let Some(file) = self.files.borrow().get(path) {
            return Rc::clone(file);
        }
        let file: Rc<[u8]> = self.host.read(path).into();
        if is_kept {
            let mut files = self.files.borrow_mut();
            files.insert(path.to_vec(), Rc::clone(&file));
        }
        file
    }

    /// Whether the theme draws a picture for this letter.
    pub(super) fn is_picture(&self, letter: u32) -> bool {
        self.pictures.borrow().contains_key(&letter)
    }

    pub(super) fn picture(&self, letter: u32) -> Option<(H::Picture, (f32, f32))> {
        let pictures = self.pictures.borrow();
        let path = pictures.get(&letter)?;
        self.host.has_file(path).then(|| self.host.picture(path))?
    }

    /// Looks for the pictures of the letters, once the theme has changed: those of `fontoverrides`.
    pub fn find_pictures(&self) {
        let flags = (0xF300..).zip(FLAGS);
        let mut pictures: HashMap<u32, Vec<u8>> = flags
            .map(|(letter, name)| (letter, format!(":/flags/{name}.png").into_bytes()))
            .collect();
        // The first folder has the last word
        for folder in self.host.folders().iter().rev() {
            for file in disk::list(&combine(folder, b"fontoverrides"), None) {
                let is_png = extension(&file.path, false).eq_ignore_ascii_case(b"png");
                let letter = from_hex(stem(&file.path));
                if is_png && !file.is_folder && !disk::is_hidden(&file.path) && letter >= 0xF000 {
                    pictures.insert(letter, file.path);
                }
            }
        }
        *self.pictures.borrow_mut() = pictures;
    }
}
