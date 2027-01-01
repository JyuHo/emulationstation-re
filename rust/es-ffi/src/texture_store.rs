//! The pictures on the screen: how they are read, and when they leave the memory.

use crate::pictures::{Area, LimitData, Pixels as Size};
use crate::text::{append_to_vec, Append, Text};
use es_utils::pictures::{flip, Limit, Pair};
use es_utils::shared::Shared;
use es_utils::shown::{Library, Shown};
use es_utils::texture_memory::Memory;
use es_utils::texture_store::api::{Decoded, Folders, Host, Level, New, Pixels};
use es_utils::texture_store::{self, Options};
use std::ffi::c_void;
use std::rc::Rc;
use std::sync::Arc;

/// A picture that C++ read. `pixels` is null if it could not.
#[repr(C)]
pub struct Read {
    pixels: *mut u8,
    size: Size,
    own: Size,
}

/// What a picture is on the card.
#[repr(C)]
pub struct NewData {
    size: Size,
    is_smooth: bool,
    is_repeated: bool,
    has_smaller_copies: bool,
}

/// Gives the memory for a drawing, from the size in its file. Null: it is not to be drawn.
type Choose = unsafe extern "C" fn(context: *mut c_void, own: Area, size: &mut Size) -> *mut u8;

/// What the pictures ask of C++. The first four are only called in the thread that draws.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Functions {
    create: unsafe extern "C" fn(&NewData, *const u8) -> u32,
    update: unsafe extern "C" fn(u32, Size, *const u8),
    bind: unsafe extern "C" fn(u32),
    destroy: unsafe extern "C" fn(u32),

    decode: unsafe extern "C" fn(file: Text, index: i32, limit: LimitData, out: &mut Read),
    /// Frees what `decode` gave
    free: unsafe extern "C" fn(*mut u8),
    /// `file` ends with a zero, and can be changed
    draw: unsafe extern "C" fn(file: *mut u8, context: *mut c_void, choose: Choose) -> bool,
    reads_documents: unsafe extern "C" fn() -> bool,
    document_page: unsafe extern "C" fn(Text, i32, i32, out: *mut c_void, append: Append),
    video_picture: unsafe extern "C" fn(video: Text, to: Text) -> bool,

    screen: unsafe extern "C" fn() -> Size,
    saves_memory: unsafe extern "C" fn() -> bool,
    reads_later: unsafe extern "C" fn() -> bool,
    max_memory: unsafe extern "C" fn() -> usize,
    home: unsafe extern "C" fn(out: *mut c_void, append: Append),
    cache: unsafe extern "C" fn(out: *mut c_void, append: Append),
    resource_path: unsafe extern "C" fn(path: Text, out: *mut c_void, append: Append),
    log: unsafe extern "C" fn(Level, Text),
}

/// Pixels of C++.
struct Memory4 {
    pixels: *const u8,
    length: usize,
    free: Option<unsafe extern "C" fn(*mut u8)>,
}

// SAFETY: nothing else changes these pixels while they are read, see `es_texture_show`
unsafe impl Send for Memory4 {}

impl AsRef<[u8]> for Memory4 {
    fn as_ref(&self) -> &[u8] {
        // SAFETY: C++ gave this size with the pixels, that are not null
        unsafe { std::slice::from_raw_parts(self.pixels, self.length) }
    }
}

impl Drop for Memory4 {
    fn drop(&mut self) {
        if let Some(free) = self.free {
            // SAFETY: they come from `decode`, and are only freed here
            unsafe { free(self.pixels.cast_mut()) };
        }
    }
}

fn bytes(size: Pair<i32>) -> usize {
    let length = |length: i32| usize::try_from(length).unwrap_or(0);
    length(size.0) * length(size.1) * 4
}

/// What `choose` of `draw` fills.
struct Drawing<'a> {
    choose: &'a mut dyn FnMut(Pair<f32>) -> Option<Pair<i32>>,
    pixels: Vec<u8>,
    size: Pair<i32>,
}

/// # Safety
/// `context` is the `Drawing` that `Functions::draw` was called with.
unsafe extern "C" fn choose(context: *mut c_void, own: Area, size: &mut Size) -> *mut u8 {
    // SAFETY: guaranteed by the caller
    let drawing = unsafe { &mut *context.cast::<Drawing>() };
    let Some(chosen) = (drawing.choose)(own.get()) else {
        return std::ptr::null_mut();
    };
    let length = bytes(chosen);
    // A very large drawing is not shown, instead of stopping ES
    if length == 0 || drawing.pixels.try_reserve_exact(length).is_err() {
        return std::ptr::null_mut();
    }
    drawing.pixels.resize(length, 0);
    drawing.size = chosen;
    *size = chosen.into();
    drawing.pixels.as_mut_ptr()
}

impl Functions {
    fn text(&self, get: unsafe extern "C" fn(*mut c_void, Append)) -> Vec<u8> {
        let mut text = Vec::new();
        // SAFETY: guaranteed by the caller of `es_textures_open`, and the first value is a `Vec<u8>`
        unsafe { get((&raw mut text).cast(), append_to_vec) };
        text
    }
}

impl Host for Functions {
    fn create(&self, new: New, pixels: &[u8]) -> u32 {
        if pixels.len() < bytes(new.size) {
            return 0;
        }
        let new = NewData {
            size: new.size.into(),
            is_smooth: new.is_smooth,
            is_repeated: new.is_repeated,
            has_smaller_copies: new.has_smaller_copies,
        };
        // SAFETY: guaranteed by the caller of `es_textures_open`, as for all the functions below
        unsafe { (self.create)(&new, pixels.as_ptr()) }
    }

    fn update(&self, id: u32, size: Pair<i32>, pixels: &[u8]) {
        if pixels.len() >= bytes(size) {
            // SAFETY: as above
            unsafe { (self.update)(id, size.into(), pixels.as_ptr()) };
        }
    }

    fn bind(&self, id: u32) {
        // SAFETY: as above
        unsafe { (self.bind)(id) };
    }

    fn destroy(&self, id: u32) {
        // SAFETY: as above
        unsafe { (self.destroy)(id) };
    }

    fn decode(&self, file: &[u8], index: i32, limit: Limit) -> Option<Decoded> {
        let mut read = Read {
            pixels: std::ptr::null_mut(),
            size: (0, 0).into(),
            own: (0, 0).into(),
        };
        // SAFETY: as above
        unsafe { (self.decode)(file.into(), index, limit.into(), &mut read) };
        if read.pixels.is_null() {
            return None;
        }
        let pixels = Memory4 {
            pixels: read.pixels,
            length: bytes(read.size.get()),
            free: Some(self.free),
        };
        Some(Decoded {
            pixels: Box::new(pixels),
            size: read.size.get(),
            own: read.own.get(),
        })
    }

    fn draw(
        &self,
        file: &[u8],
        with: &mut dyn FnMut(Pair<f32>) -> Option<Pair<i32>>,
    ) -> Option<Vec<u8>> {
        let mut file = [file, b"\0"].concat();
        let mut drawing = Drawing {
            choose: with,
            pixels: Vec::new(),
            size: (0, 0),
        };
        let context = (&raw mut drawing).cast();
        // SAFETY: as above
        let is_drawn = unsafe { (self.draw)(file.as_mut_ptr(), context, choose) };
        if !is_drawn || drawing.pixels.is_empty() {
            return None;
        }
        flip(
            &mut drawing.pixels,
            usize::try_from(drawing.size.0).unwrap_or(0),
        );
        Some(drawing.pixels)
    }

    fn reads_documents(&self) -> bool {
        // SAFETY: as above
        unsafe { (self.reads_documents)() }
    }

    fn document_page(&self, document: &[u8], page: i32, dpi: i32) -> Vec<u8> {
        let mut path = Vec::new();
        let out = (&raw mut path).cast();
        // SAFETY: as above
        unsafe { (self.document_page)(document.into(), page, dpi, out, append_to_vec) };
        path
    }

    fn video_picture(&self, video: &[u8], to: &[u8]) -> bool {
        // SAFETY: as above
        unsafe { (self.video_picture)(video.into(), to.into()) }
    }

    fn screen(&self) -> Pair<i32> {
        // SAFETY: as above
        unsafe { (self.screen)() }.get()
    }

    fn saves_memory(&self) -> bool {
        // SAFETY: as above
        unsafe { (self.saves_memory)() }
    }

    fn max_memory(&self) -> usize {
        // SAFETY: as above
        unsafe { (self.max_memory)() }
    }

    fn folders(&self) -> Folders {
        Folders {
            home: self.text(self.home),
            cache: self.text(self.cache),
        }
    }

    fn resource_path(&self, path: &[u8]) -> Vec<u8> {
        let mut full = Vec::new();
        let out = (&raw mut full).cast();
        // SAFETY: as above
        unsafe { (self.resource_path)(path.into(), out, append_to_vec) };
        full
    }

    fn log(&self, level: Level, text: &str) {
        // SAFETY: as above
        unsafe { (self.log)(level, text.as_bytes().into()) };
    }
}

/// What makes two pictures different, besides their file.
#[derive(PartialEq, Eq, PartialOrd, Ord)]
struct Key {
    path: Vec<u8>,
    is_repeated: bool,
    is_smooth: bool,
    group: Vec<u8>,
}

/// All the pictures of ES.
#[derive(Clone)]
pub struct Store {
    functions: Functions,
    all: Arc<texture_store::Store<Functions>>,
    shared: Rc<Shared<Key, Shown>>,
}

/// A picture that a component shows. Other ones can have the same.
pub struct Texture(pub Shown);

/// The picture of a component, for C++. Null if it has none.
pub fn give(texture: Option<&Shown>) -> *mut Texture {
    let texture = texture.map(|texture| Box::new(Texture(Arc::clone(texture))));
    texture.map_or(std::ptr::null_mut(), Box::into_raw)
}

pub fn shown(texture: Option<&Texture>) -> Option<Shown> {
    texture.map(|texture| Arc::clone(&texture.0))
}

/// What is asked for a picture.
struct Asked<'a> {
    path: &'a [u8],
    group: &'a [u8],
    options: Options,
    limit: Option<Limit>,
    is_shared: bool,
}

impl Store {
    fn open(&self, asked: &Asked, limit: Option<Limit>) -> Shown {
        Arc::new(self.all.open(asked.path, asked.options, limit))
    }

    /// The one that another component shows, if there is one, or a new one.
    fn share(&self, asked: &Asked) -> Shown {
        if asked.path.is_empty() {
            // Its pixels are given later
            let texture = self.open(asked, None);
            self.shared.follow(&texture);
            return texture;
        }

        let key = Key {
            path: asked.path.to_vec(),
            is_repeated: asked.options.is_repeated,
            is_smooth: asked.options.is_smooth,
            group: asked.group.to_vec(),
        };
        if let Some(texture) = self.shared.find(&key) {
            if let Some(limit) = asked.limit {
                texture.show_in(limit);
            }
            return texture;
        }
        let texture = self.open(asked, asked.limit);
        if asked.is_shared {
            self.shared.share(key, &texture);
        }
        texture
    }
}

impl Library for Store {
    fn resource(&self, path: &[u8], is_repeated: bool, is_smooth: bool) -> Shown {
        self.share(&Asked {
            path,
            group: b"",
            options: Options {
                is_repeated,
                is_smooth,
                is_kept: true,
                is_read_later: false,
            },
            limit: None,
            is_shared: true,
        })
    }

    fn picture(&self, path: &[u8], is_smooth: bool, limit: Option<Limit>) -> Shown {
        // SAFETY: guaranteed by the caller of `es_textures_open`
        let is_read_later = unsafe { (self.functions.reads_later)() };
        self.share(&Asked {
            path,
            group: b"",
            options: Options {
                is_repeated: false,
                is_smooth,
                // The files of ES do not leave the memory
                is_kept: path.starts_with(b":"),
                is_read_later,
            },
            limit,
            is_shared: true,
        })
    }

    fn picture_now(&self, path: &[u8], is_smooth: bool, limit: Option<Limit>) -> Shown {
        self.share(&Asked {
            path,
            group: b"",
            options: Options {
                is_repeated: false,
                is_smooth,
                // The files of ES do not leave the memory
                is_kept: path.starts_with(b":"),
                is_read_later: false,
            },
            limit,
            is_shared: true,
        })
    }

    fn screen(&self) -> es_utils::component::Pair {
        let (width, height) = Host::screen(&self.functions);
        [width as f32, height as f32]
    }
}

/// # Safety
/// `functions` can be called until `es_textures_close`: the first four in the thread that uses the pictures, the others
/// in any thread.
#[no_mangle]
pub unsafe extern "C" fn es_textures_open(functions: &Functions) -> *mut Store {
    Box::into_raw(Box::new(Store {
        functions: *functions,
        all: texture_store::Store::new(*functions),
        shared: Rc::default(),
    }))
}

/// Waits for the threads. The pictures that still exist can be closed after.
///
/// # Safety
/// `store` comes from `es_textures_open`, and it is not used after. Null does nothing.
#[no_mangle]
pub unsafe extern "C" fn es_textures_close(store: *mut Store) {
    if store.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    unsafe { Box::from_raw(store) }.all.close();
}

#[no_mangle]
pub extern "C" fn es_textures_memory(store: &Store, memory: Memory) -> usize {
    store.all.memory(memory)
}

#[no_mangle]
pub extern "C" fn es_textures_clean_up(store: &Store) {
    store.all.clean_up();
}

/// Forgets those that are closed.
#[no_mangle]
pub extern "C" fn es_textures_forget_closed(store: &Store) {
    store.shared.clean_up();
}

/// The graphics card is for another program, or its context is made again.
#[no_mangle]
pub extern "C" fn es_textures_unload_all(store: &Store) {
    store.shared.unload_all();
}

/// Those that `es_textures_unload_all` took away.
#[no_mangle]
pub extern "C" fn es_textures_reload_all(store: &Store) {
    store.shared.reload_all();
}

/// It does not leave the graphics card the next time that the others do.
#[no_mangle]
pub extern "C" fn es_textures_keep_once(store: &Store, texture: &Texture) {
    store.shared.keep_once(&texture.0);
}

#[no_mangle]
pub extern "C" fn es_textures_clear_queue(store: &Store) {
    store.all.clear_queue();
}

#[no_mangle]
pub extern "C" fn es_textures_queue_length(store: &Store) -> usize {
    store.all.queue_length()
}

#[no_mangle]
pub extern "C" fn es_textures_pause(store: &Store, is_paused: bool) {
    store.all.pause(is_paused);
}

/// `EsTextureOptions`.
#[repr(C)]
pub struct OptionsData {
    is_repeated: bool,
    is_smooth: bool,
    is_kept: bool,
    is_read_later: bool,
}

impl OptionsData {
    fn get(&self) -> Options {
        Options {
            is_repeated: self.is_repeated,
            is_smooth: self.is_smooth,
            is_kept: self.is_kept,
            is_read_later: self.is_read_later,
        }
    }
}

/// # Safety
/// The text is valid. The result is closed with `es_texture_close`.
#[no_mangle]
pub unsafe extern "C" fn es_texture_open(
    store: &Store,
    path: Text,
    options: OptionsData,
    limit: Option<&LimitData>,
) -> *mut Texture {
    let limit = limit.map(|limit| limit.get());
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let texture: Shown = Arc::new(store.all.open(path, options.get(), limit));
    give(Some(&texture))
}

/// The one that another component shows, if there is one: `limit` is then also for it. Otherwise it is open, and with
/// `is_shared` the next ones find it. `group`: components of different groups do not share it.
///
/// # Safety
/// The texts are valid. The result is closed with `es_texture_close`.
#[no_mangle]
pub unsafe extern "C" fn es_texture_share(
    store: &Store,
    path: Text,
    group: Text,
    options: OptionsData,
    limit: Option<&LimitData>,
    is_shared: bool,
) -> *mut Texture {
    // SAFETY: guaranteed by the caller
    let (path, group) = unsafe { (path.get(), group.get()) };
    give(Some(&store.share(&Asked {
        path,
        group,
        options: options.get(),
        limit: limit.map(|limit| limit.get()),
        is_shared,
    })))
}

/// # Safety
/// `texture` comes from `es_texture_open`, and it is not used after. Null does nothing.
#[no_mangle]
pub unsafe extern "C" fn es_texture_close(texture: *mut Texture) {
    if texture.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    drop(unsafe { Box::from_raw(texture) });
}

#[no_mangle]
pub extern "C" fn es_texture_ask(texture: &Texture) {
    texture.0.ask();
}

#[no_mangle]
pub extern "C" fn es_texture_bind(texture: &Texture) -> bool {
    texture.0.bind()
}

/// Whether another component shows it.
#[no_mangle]
pub extern "C" fn es_texture_is_shared(texture: &Texture) -> bool {
    Arc::strong_count(&texture.0) > 1
}

#[no_mangle]
pub extern "C" fn es_texture_cancel(texture: &Texture) {
    texture.0.cancel();
}

#[no_mangle]
pub extern "C" fn es_texture_show_in(texture: &Texture, limit: LimitData) {
    texture.0.show_in(limit.get());
}

#[no_mangle]
pub extern "C" fn es_texture_grow(texture: &Texture, asked: Area) {
    texture.0.grow(asked.get());
}

/// # Safety
/// The file is valid.
#[no_mangle]
pub unsafe extern "C" fn es_texture_replace(texture: &Texture, file: Text) {
    // SAFETY: guaranteed by the caller
    texture.0.replace(unsafe { file.get() });
}

/// Shows the pixels of a video.
///
/// # Safety
/// `pixels` has 4 bytes for each pixel of `size`. It is valid until the next call, `es_texture_unload` or
/// `es_texture_close`. Something else can change it, as long as the picture is not used at the same time.
#[no_mangle]
pub unsafe extern "C" fn es_texture_show(texture: &Texture, pixels: *const u8, size: Size) {
    if pixels.is_null() {
        return;
    }
    let size = size.get();
    let pixels: Pixels = Box::new(Memory4 {
        pixels,
        length: bytes(size),
        free: None,
    });
    texture.0.show(pixels, size);
}

#[no_mangle]
pub extern "C" fn es_texture_unload(texture: &Texture) -> bool {
    texture.0.unload()
}

#[no_mangle]
pub extern "C" fn es_texture_size(texture: &Texture) -> Size {
    texture.0.sizes().0.into()
}

/// The size in its file.
#[no_mangle]
pub extern "C" fn es_texture_own_size(texture: &Texture) -> Area {
    texture.0.sizes().1.into()
}

#[no_mangle]
pub extern "C" fn es_texture_is_loaded(texture: &Texture) -> bool {
    texture.0.is_loaded()
}

#[no_mangle]
pub extern "C" fn es_texture_is_repeated(texture: &Texture) -> bool {
    texture.0.is_repeated()
}

#[no_mangle]
pub extern "C" fn es_texture_is_drawing(texture: &Texture) -> bool {
    texture.0.is_drawing()
}

#[no_mangle]
pub extern "C" fn es_texture_set_required(texture: &Texture, is_required: bool) {
    texture.0.set_required(is_required);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn null_handles_are_ignored() {
        // SAFETY: null is accepted
        unsafe {
            es_textures_close(std::ptr::null_mut());
            es_texture_close(std::ptr::null_mut());
        }
    }
}
