//! The fonts and the texts on the screen. FreeType, HarfBuzz and FriBidi stay in C++.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::component::Pair;
use es_utils::fonts::api::{Drawn, Face, Host, Joined, Look};
use es_utils::fonts::{self, Glow, TextStyle};
use es_utils::frame_probe::Vertex;
use es_utils::geometry::Transform;
use es_utils::shared::{Resource, Shared};
use es_utils::text_drawing::{from_right, Alignment};
use es_utils::text_layout::Size;
use es_utils::written::{self, Pen, Written};
use std::cell::{RefCell, RefMut};
use std::ffi::c_void;
use std::ptr::null;
use std::rc::Rc;

/// `EsFontLetter`: valid until the next call with the same font.
#[repr(C)]
pub struct LetterData {
    width: i32,
    height: i32,
    bearing: [f32; 2],
    advance: f32,
    pixels: *const u8,
    /// The bytes from a row to the next one
    pitch: i32,
    /// 8 pixels in each byte
    is_black: bool,
}

/// `EsFontLook`.
#[repr(C)]
pub struct LookData {
    shader: *const c_void,
    /// -1: no outline
    outline: i32,
    outline_color: u32,
}

/// `EsFontFunctions`.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Functions {
    open: unsafe extern "C" fn(file: *const u8, length: usize, size: i32) -> *mut c_void,
    close: unsafe extern "C" fn(face: *mut c_void),
    index: unsafe extern "C" fn(face: *mut c_void, letter: u32) -> u32,
    draw_letter: unsafe extern "C" fn(face: *mut c_void, index: u32, out: &mut LetterData) -> bool,
    kerning: unsafe extern "C" fn(face: *mut c_void, before: u32, index: u32) -> f32,
    join: Option<
        unsafe extern "C" fn(
            face: *mut c_void,
            line: Text,
            out: *mut c_void,
            add: unsafe extern "C" fn(*mut c_void, &Joined),
        ),
    >,
    from_right: unsafe extern "C" fn(text: Text, out: *mut c_void, append: Append) -> bool,

    read: unsafe extern "C" fn(path: Text, out: *mut c_void, append: Append),
    has_file: unsafe extern "C" fn(path: Text) -> bool,
    folders: unsafe extern "C" fn(out: *mut c_void, add: Append),
    picture: unsafe extern "C" fn(path: Text, size: &mut [f32; 2]) -> *mut c_void,
    free_picture: unsafe extern "C" fn(picture: *mut c_void),
    screen_width: unsafe extern "C" fn() -> i32,
    is_between_pixels: unsafe extern "C" fn() -> bool,
    error: unsafe extern "C" fn(Text),

    create: unsafe extern "C" fn(side: i32) -> u32,
    update: unsafe extern "C" fn(id: u32, place: &[i32; 4], pixels: *const u8),
    destroy: unsafe extern "C" fn(id: u32),
    bind: unsafe extern "C" fn(id: u32),
    set_matrix: unsafe extern "C" fn(matrix: &[f32; 16]),
    draw: unsafe extern "C" fn(*mut Vertex, count: usize, look: &LookData, is_changed: bool),
    draw_picture: unsafe extern "C" fn(picture: *mut c_void, corners: &mut [Vertex; 4]),
}

/// A font that C++ opened.
pub struct OpenFace {
    face: *mut c_void,
    functions: Functions,
}

impl Drop for OpenFace {
    fn drop(&mut self) {
        // SAFETY: it comes from `open`, and is only closed here
        unsafe { (self.functions.close)(self.face) };
    }
}

/// # Safety
/// The letter comes from `draw_letter`, that was just called.
unsafe fn pixels(letter: &LetterData) -> Vec<u8> {
    let length = |length: i32| usize::try_from(length).unwrap_or(0);
    let (width, height, pitch) = (
        length(letter.width),
        length(letter.height),
        length(letter.pitch),
    );
    let mut out = vec![0; width * height];
    let row_length = if letter.is_black {
        width.div_ceil(8)
    } else {
        width
    };
    if out.is_empty() || letter.pixels.is_null() || row_length > pitch {
        return out;
    }
    for (row, out) in out.chunks_exact_mut(width).enumerate() {
        // SAFETY: there are `height` rows, that start each `pitch` bytes and are not longer
        let from =
            unsafe { std::slice::from_raw_parts(letter.pixels.add(row * pitch), row_length) };
        if letter.is_black {
            for (x, pixel) in out.iter_mut().enumerate() {
                let is_set = from[x / 8] & (0x80 >> (x % 8)) != 0;
                *pixel = if is_set { 0xFF } else { 0 };
            }
        } else {
            out.copy_from_slice(from);
        }
    }
    out
}

/// # Safety
/// `out` is a `Vec<Joined>`.
unsafe extern "C" fn add_joined(out: *mut c_void, letter: &Joined) {
    // SAFETY: guaranteed by the caller
    unsafe { &mut *out.cast::<Vec<Joined>>() }.push(*letter);
}

// SAFETY, for all: the face is open, and the functions accept it, see `es_fonts_open`
impl Face for OpenFace {
    fn index(&self, letter: u32) -> u32 {
        // SAFETY: see above
        unsafe { (self.functions.index)(self.face, letter) }
    }

    fn draw(&self, index: u32) -> Option<Drawn> {
        let mut letter = LetterData {
            width: 0,
            height: 0,
            bearing: [0.0; 2],
            advance: 0.0,
            pixels: std::ptr::null(),
            pitch: 0,
            is_black: false,
        };
        // SAFETY: see above
        let is_drawn = unsafe { (self.functions.draw_letter)(self.face, index, &mut letter) };
        is_drawn.then(|| Drawn {
            size: (letter.width, letter.height),
            bearing: letter.bearing,
            advance: letter.advance,
            // SAFETY: it was just drawn
            pixels: unsafe { pixels(&letter) },
        })
    }

    fn kerning(&self, before: u32, index: u32) -> f32 {
        // SAFETY: see above
        unsafe { (self.functions.kerning)(self.face, before, index) }
    }

    fn join(&self, line: &[u8]) -> Option<Vec<Joined>> {
        let mut letters: Vec<Joined> = Vec::new();
        let out = (&raw mut letters).cast();
        // SAFETY: see above
        unsafe { (self.functions.join?)(self.face, line.into(), out, add_joined) };
        (!letters.is_empty()).then_some(letters)
    }
}

/// A picture of the theme, of C++.
pub struct Picture {
    picture: *mut c_void,
    free: unsafe extern "C" fn(*mut c_void),
}

impl Drop for Picture {
    fn drop(&mut self) {
        // SAFETY: it comes from `picture`, and is only freed here
        unsafe { (self.free)(self.picture) };
    }
}

/// # Safety
/// `out` is a `Vec<Vec<u8>>`, and the text is valid.
unsafe extern "C" fn add_folder(out: *mut c_void, text: *const u8, length: usize) {
    let mut folder = Vec::new();
    // SAFETY: guaranteed by the caller
    unsafe {
        append_to_vec((&raw mut folder).cast(), text, length);
        &mut *out.cast::<Vec<Vec<u8>>>()
    }
    .push(folder);
}

// SAFETY, for all: guaranteed by the caller of `es_fonts_open`
impl Host for Functions {
    type Face = OpenFace;
    type Picture = Picture;

    fn open(&self, file: &[u8], size: i32) -> Option<OpenFace> {
        // SAFETY: see above
        let face = unsafe { (self.open)(file.as_ptr(), file.len(), size) };
        (!face.is_null()).then_some(OpenFace {
            face,
            functions: *self,
        })
    }

    fn can_join(&self) -> bool {
        self.join.is_some()
    }

    fn turn_from_right(&self, text: &[u8]) -> Option<Vec<u8>> {
        let mut turned = Vec::new();
        let out = (&raw mut turned).cast();
        // SAFETY: see above
        unsafe { (self.from_right)(text.into(), out, append_to_vec) }.then_some(turned)
    }

    fn read(&self, path: &[u8]) -> Vec<u8> {
        let mut file = Vec::new();
        // SAFETY: see above
        unsafe { (self.read)(path.into(), (&raw mut file).cast(), append_to_vec) };
        file
    }

    fn has_file(&self, path: &[u8]) -> bool {
        // SAFETY: see above
        unsafe { (self.has_file)(path.into()) }
    }

    fn folders(&self) -> Vec<Vec<u8>> {
        let mut folders: Vec<Vec<u8>> = Vec::new();
        // SAFETY: see above
        unsafe { (self.folders)((&raw mut folders).cast(), add_folder) };
        folders
    }

    fn picture(&self, path: &[u8]) -> Option<(Picture, (f32, f32))> {
        let mut size = [0.0; 2];
        // SAFETY: see above
        let picture = unsafe { (self.picture)(path.into(), &mut size) };
        let free = self.free_picture;
        (!picture.is_null()).then(|| (Picture { picture, free }, size.into()))
    }

    fn screen_width(&self) -> i32 {
        // SAFETY: see above
        unsafe { (self.screen_width)() }
    }

    fn is_between_pixels(&self) -> bool {
        // SAFETY: see above
        unsafe { (self.is_between_pixels)() }
    }

    fn error(&self, text: &str) {
        // SAFETY: see above
        unsafe { (self.error)(text.as_bytes().into()) };
    }

    fn create(&self, side: i32) -> u32 {
        // SAFETY: see above
        unsafe { (self.create)(side) }
    }

    fn update(&self, id: u32, place: (i32, i32), size: (i32, i32), pixels: &[u8]) {
        let place = [place.0, place.1, size.0, size.1];
        // SAFETY: see above
        unsafe { (self.update)(id, &place, pixels.as_ptr()) };
    }

    fn destroy(&self, id: u32) {
        // SAFETY: see above
        unsafe { (self.destroy)(id) };
    }

    fn bind(&self, id: u32) {
        // SAFETY: see above
        unsafe { (self.bind)(id) };
    }

    fn set_matrix(&self, matrix: &Transform) {
        // SAFETY: see above
        unsafe { (self.set_matrix)(&matrix.0) };
    }

    fn draw(&self, letters: &mut [Vertex], look: Look, is_changed: bool) {
        let mut data = LookData {
            shader: std::ptr::null(),
            outline: -1,
            outline_color: 0,
        };
        match look {
            Look::Plain => {}
            Look::Shader(shader) => data.shader = shader,
            Look::Outline(width, color) => (data.outline, data.outline_color) = (width, color),
        }
        // SAFETY: see above
        unsafe { (self.draw)(letters.as_mut_ptr(), letters.len(), &data, is_changed) };
    }

    fn draw_picture(&self, picture: &Picture, corners: &mut [Vertex; 4]) {
        // SAFETY: see above
        unsafe { (self.draw_picture)(picture.picture, corners) };
    }
}

/// What all the fonts share.
pub struct Library {
    all: Rc<fonts::Library<Functions>>,
    /// By their file and their size
    shared: Shared<(Vec<u8>, i32), Rc<OpenFont>>,
}

/// A font that components share.
pub struct OpenFont(RefCell<fonts::Font<Functions>>);

impl Resource for OpenFont {
    fn unload(&self) -> bool {
        self.0.borrow_mut().unload()
    }

    fn reload(&self) {
        self.0.borrow_mut().reload();
    }
}

/// The height of a line of the components, from the one of the letters.
const LINE: f32 = 1.5;

impl written::Font for OpenFont {
    fn size(&self, text: &[u8]) -> Pair {
        let size = self.0.borrow_mut().text_size(text, LINE, 0.0);
        [size.width, size.height]
    }

    fn size_with(&self, text: &[u8], line: f32) -> Pair {
        let size = self.0.borrow_mut().text_size(text, line, 0.0);
        [size.width, size.height]
    }

    fn line(&self, spacing: f32) -> f32 {
        self.0.borrow().line(spacing)
    }

    fn letter_height(&self) -> f32 {
        self.0.borrow_mut().letter_height()
    }

    fn wrap(&self, text: &[u8], width: f32, letters: f32) -> Vec<u8> {
        self.0.borrow_mut().wrap(text, width, letters)
    }

    fn write(&self, text: &[u8], place: Pair, color: u32) -> Box<dyn Written> {
        let style = TextStyle {
            place,
            width: 0.0,
            alignment: Alignment::Left,
            line: LINE,
            letters: 0.0,
            color,
        };
        Box::new(DrawnText(self.0.borrow_mut().write(text, &style)))
    }

    fn write_styled(&self, text: &[u8], fit: &written::Style) -> Box<dyn Written> {
        let style = TextStyle {
            place: fit.place,
            width: fit.width,
            alignment: fit.alignment,
            line: fit.line,
            letters: 0.0,
            color: fit.color,
        };
        Box::new(DrawnText(self.0.borrow_mut().write(text, &style)))
    }
}

pub struct Font(Rc<OpenFont>);

impl Font {
    /// For a component that is written in Rust.
    pub fn pen(&self) -> Pen {
        Rc::<OpenFont>::clone(&self.0)
    }
}

impl Font {
    fn get(&self) -> RefMut<'_, fonts::Font<Functions>> {
        self.0 .0.borrow_mut()
    }
}

/// A text that is written, to draw many times.
pub struct DrawnText(fonts::DrawnText<Functions>);

impl Written for DrawnText {
    fn size(&self) -> Pair {
        [self.0.size.width, self.0.size.height]
    }

    fn set_color(&mut self, color: u32) {
        self.0.set_color(color, None);
    }

    fn draw(&mut self) {
        self.0.draw(null(), true);
    }

    fn draw_at(&mut self, place: &Transform, glow: &Glow) {
        self.0.draw_at(place, glow, null());
    }
}

#[repr(C)]
pub struct SizeData {
    width: f32,
    height: f32,
}

impl From<Size> for SizeData {
    fn from(size: Size) -> Self {
        Self {
            width: size.width,
            height: size.height,
        }
    }
}

/// The result is never freed.
///
/// # Safety
/// The functions can be called at any time, in the thread that uses the fonts, and do not use the fonts.
#[no_mangle]
pub unsafe extern "C" fn es_fonts_open(functions: &Functions) -> *mut Library {
    Box::into_raw(Box::new(Library {
        all: fonts::Library::new(*functions),
        shared: Shared::default(),
    }))
}

/// Looks for the pictures that the theme draws instead of some letters.
#[no_mangle]
pub extern "C" fn es_fonts_find_pictures(library: &Library) {
    library.all.find_pictures();
}

/// # Safety
/// The path is valid. The result is closed with `es_font_close`.
#[no_mangle]
pub unsafe extern "C" fn es_font_open(library: &Library, path: Text, size: i32) -> *mut Font {
    // SAFETY: guaranteed by the caller
    Box::into_raw(Box::new(open(library, unsafe { path.get() }, size)))
}

fn open(library: &Library, path: &[u8], size: i32) -> Font {
    let font = fonts::Font::new(&library.all, path, size);
    Font(Rc::new(OpenFont(RefCell::new(font))))
}

/// The one that is already open in this file and this size, or a new one. `drawn`: the size of its letters.
///
/// # Safety
/// The path is valid. The result is closed with `es_font_close`.
#[no_mangle]
pub unsafe extern "C" fn es_font_share(
    library: &Library,
    path: Text,
    size: i32,
    drawn: i32,
) -> *mut Font {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let key = (path.to_vec(), size);
    let font = library.shared.find(&key).map_or_else(
        || {
            let font = open(library, path, drawn);
            library.shared.share(key, &font.0);
            font
        },
        Font,
    );
    Box::into_raw(Box::new(font))
}

#[no_mangle]
pub extern "C" fn es_font_is_same(font: &Font, other: &Font) -> bool {
    Rc::ptr_eq(&font.0, &other.0)
}

/// The graphics card is for another program, or its context is made again.
#[no_mangle]
pub extern "C" fn es_fonts_unload_all(library: &Library) {
    library.shared.unload_all();
}

/// Those that `es_fonts_unload_all` took away.
#[no_mangle]
pub extern "C" fn es_fonts_reload_all(library: &Library) {
    library.shared.reload_all();
}

/// It does not leave the graphics card the next time that the others do.
#[no_mangle]
pub extern "C" fn es_fonts_keep_once(library: &Library, font: &Font) {
    library.shared.keep_once(&font.0);
}

/// The bytes of all the fonts on the graphics card.
#[no_mangle]
pub extern "C" fn es_fonts_memory(library: &Library) -> usize {
    library.shared.clean_up();
    let fonts = library.shared.all_shared();
    fonts.iter().map(|font| font.0.borrow().memory()).sum()
}

/// # Safety
/// `font` comes from `es_font_open`, and it is not used after. Null does nothing.
#[no_mangle]
pub unsafe extern "C" fn es_font_close(font: *mut Font) {
    if font.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    drop(unsafe { Box::from_raw(font) });
}

#[no_mangle]
pub extern "C" fn es_font_unload(font: &Font) -> bool {
    font.get().unload()
}

#[no_mangle]
pub extern "C" fn es_font_reload(font: &Font) {
    font.get().reload();
}

#[no_mangle]
pub extern "C" fn es_font_memory(font: &Font) -> usize {
    font.get().memory()
}

#[no_mangle]
pub extern "C" fn es_font_line(font: &Font, spacing: f32) -> f32 {
    font.get().line(spacing)
}

#[no_mangle]
pub extern "C" fn es_font_letter_height(font: &Font) -> f32 {
    font.get().letter_height()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_font_text_size(
    font: &Font,
    text: Text,
    line: f32,
    letters: f32,
) -> SizeData {
    // SAFETY: guaranteed by the caller
    let text = unsafe { text.get() };
    font.get().text_size(text, line, letters).into()
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_font_wrap(
    font: &Font,
    text: Text,
    width: f32,
    letters: f32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (text, mut out) = unsafe { (text.get(), sink(out, append)) };
    out(&font.get().wrap(text, width, letters));
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_font_cursor_place(
    font: &Font,
    text: Text,
    cursor: usize,
    width: f32,
    line: f32,
    letters: f32,
) -> SizeData {
    // SAFETY: guaranteed by the caller
    let text = unsafe { text.get() };
    let place = font
        .get()
        .cursor_place(text, cursor, width, (line, letters));
    place.into()
}

/// `EsTextStyle`.
#[repr(C)]
pub struct StyleData {
    place: [f32; 2],
    width: f32,
    line: f32,
    letters: f32,
    color: u32,
    alignment: Alignment,
}

/// # Safety
/// The text is valid. The result is closed with `es_drawn_text_close`.
#[no_mangle]
pub unsafe extern "C" fn es_font_write(
    font: &Font,
    text: Text,
    style: &StyleData,
) -> *mut DrawnText {
    let style = TextStyle {
        place: style.place,
        width: style.width,
        alignment: style.alignment,
        line: style.line,
        letters: style.letters,
        color: style.color,
    };
    // SAFETY: guaranteed by the caller
    let drawn = font.get().write(unsafe { text.get() }, &style);
    Box::into_raw(Box::new(DrawnText(drawn)))
}

/// # Safety
/// `text` comes from `es_font_write`, and it is not used after. Null does nothing.
#[no_mangle]
pub unsafe extern "C" fn es_drawn_text_close(text: *mut DrawnText) {
    if text.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    drop(unsafe { Box::from_raw(text) });
}

#[no_mangle]
pub extern "C" fn es_drawn_text_size(text: &DrawnText) -> SizeData {
    text.0.size.into()
}

/// `in_brackets` is null if what is in brackets has the same color.
#[no_mangle]
pub extern "C" fn es_drawn_text_set_color(
    text: &mut DrawnText,
    color: u32,
    in_brackets: Option<&u32>,
) {
    text.0.set_color(color, in_brackets.copied());
}

/// `shader` is a `Renderer::ShaderInfo` or null, that is given back to `draw`.
#[no_mangle]
pub extern "C" fn es_drawn_text_draw(
    text: &mut DrawnText,
    shader: *const c_void,
    is_changed: bool,
) {
    text.0.draw(shader, is_changed);
}

/// `EsTextGlow`.
#[repr(C)]
pub struct GlowData {
    size: u32,
    color: u32,
    offset: [f32; 2],
    opacity: u8,
}

/// As above, at another place, and with what is behind the text.
#[no_mangle]
pub extern "C" fn es_drawn_text_draw_at(
    text: &mut DrawnText,
    matrix: &[f32; 16],
    glow: &GlowData,
    shader: *const c_void,
) {
    let glow = Glow {
        size: glow.size,
        color: glow.color,
        offset: glow.offset,
        opacity: glow.opacity,
    };
    text.0.draw_at(&Transform(*matrix), &glow, shader);
}

#[no_mangle]
pub extern "C" fn es_drawn_text_draw_gradient(text: &DrawnText, top: u32, bottom: u32) {
    text.0.draw_gradient(top, bottom);
}

/// The letters read from the right, in the order they are drawn.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_from_right(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (text, mut out) = unsafe { (text.get(), sink(out, append)) };
    out(&from_right(text));
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn null_handles_are_ignored() {
        // SAFETY: null is accepted
        unsafe {
            es_font_close(std::ptr::null_mut());
            es_drawn_text_close(std::ptr::null_mut());
        }
    }
}
