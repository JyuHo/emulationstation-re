//! The media paths of a game.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::game_media_paths::{self, Host as MediaHost};
use es_utils::metadata::Id;
use std::ffi::c_void;

type TextOut = unsafe extern "C" fn(
    context: *mut c_void,
    handle: *mut c_void,
    out: *mut c_void,
    append: Append,
);

/// `EsGameMediaPathsHost` of `es_rust_game_media_paths.h`.
#[repr(C)]
pub struct Host {
    context: *mut c_void,
    local_art: unsafe extern "C" fn(*mut c_void) -> bool,
    metadata: unsafe extern "C" fn(*mut c_void, *mut c_void, u8, *mut c_void, Append),
    set_metadata: unsafe extern "C" fn(*mut c_void, *mut c_void, u8, Text),
    display_name: TextOut,
    start_path: TextOutReturningBool,
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    file_type: unsafe extern "C" fn(*mut c_void, *mut c_void) -> u8,
    file_path: TextOut,
    system_name: TextOut,
    system: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    has_platform_image_viewer: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    folder_child_count: unsafe extern "C" fn(*mut c_void, *mut c_void) -> usize,
    folder_first_child: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    source_file: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    parent_game: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    draws_books: unsafe extern "C" fn(*mut c_void) -> bool,
    resource_exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
}

type TextOutReturningBool = unsafe extern "C" fn(
    context: *mut c_void,
    handle: *mut c_void,
    out: *mut c_void,
    append: Append,
) -> bool;

fn collect_text(callback: TextOut, context: *mut c_void, handle: *mut c_void) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
    unsafe {
        callback(context, handle, (&raw mut out).cast(), append_to_vec);
    }
    out
}

fn handle(pointer: *mut c_void) -> Option<usize> {
    (!pointer.is_null()).then_some(pointer as usize)
}

struct Callbacks<'a> {
    host: &'a Host,
}

impl MediaHost for Callbacks<'_> {
    type Node = usize;

    fn local_art(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.local_art)(self.host.context) }
    }

    fn metadata(&self, file: usize, id: Id) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
        unsafe {
            (self.host.metadata)(
                self.host.context,
                file as *mut c_void,
                id as u8,
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn set_metadata(&self, file: usize, id: Id, value: &[u8]) {
        // SAFETY: the value is valid during the call and the callback does not keep it
        unsafe {
            (self.host.set_metadata)(
                self.host.context,
                file as *mut c_void,
                id as u8,
                value.into(),
            );
        }
    }

    fn display_name(&self, file: usize) -> Vec<u8> {
        collect_text(
            self.host.display_name,
            self.host.context,
            file as *mut c_void,
        )
    }

    fn start_path(&self, file: usize) -> Option<Vec<u8>> {
        let mut out = Vec::new();
        // SAFETY: the callback appends a text to `out` before it returns, and does not keep it.
        let present = unsafe {
            (self.host.start_path)(
                self.host.context,
                file as *mut c_void,
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        present.then_some(out)
    }

    fn exists(&self, path: &[u8]) -> bool {
        // SAFETY: the path is valid during the call
        unsafe { (self.host.exists)(self.host.context, path.into()) }
    }

    fn file_type(&self, file: usize) -> u8 {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.file_type)(self.host.context, file as *mut c_void) }
    }

    fn file_path(&self, file: usize) -> Vec<u8> {
        collect_text(self.host.file_path, self.host.context, file as *mut c_void)
    }

    fn system_name(&self, file: usize) -> Vec<u8> {
        collect_text(
            self.host.system_name,
            self.host.context,
            file as *mut c_void,
        )
    }

    fn system(&self, file: usize) -> Option<usize> {
        // SAFETY: guaranteed by the caller of the FFI function
        handle(unsafe { (self.host.system)(self.host.context, file as *mut c_void) })
    }

    fn has_platform_image_viewer(&self, system: usize) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.has_platform_image_viewer)(self.host.context, system as *mut c_void) }
    }

    fn folder_child_count(&self, folder: usize) -> usize {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.folder_child_count)(self.host.context, folder as *mut c_void) }
    }

    fn folder_first_child(&self, folder: usize) -> Option<usize> {
        // SAFETY: guaranteed by the caller of the FFI function
        handle(unsafe { (self.host.folder_first_child)(self.host.context, folder as *mut c_void) })
    }

    fn source_file(&self, file: usize) -> Option<usize> {
        // SAFETY: guaranteed by the caller of the FFI function
        handle(unsafe { (self.host.source_file)(self.host.context, file as *mut c_void) })
    }

    fn parent_game(&self, file: usize) -> Option<usize> {
        // SAFETY: guaranteed by the caller of the FFI function
        handle(unsafe { (self.host.parent_game)(self.host.context, file as *mut c_void) })
    }

    fn draws_books(&self) -> bool {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { (self.host.draws_books)(self.host.context) }
    }

    fn resource_exists(&self, picture: &[u8]) -> bool {
        // SAFETY: the picture is valid during the call
        unsafe { (self.host.resource_exists)(self.host.context, picture.into()) }
    }
}

/// # Safety
/// The host is valid, the text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_viewed_file(
    host: &Host,
    file: Text,
    is_thumbnail: bool,
    out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { host };
    // SAFETY: guaranteed by the caller
    let file = unsafe { file.get() };
    let viewed = game_media_paths::viewed_file(&callbacks, file, is_thumbnail);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&viewed) }
}

/// # Safety
/// The host is valid, the kind is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_local_art(
    host: &Host,
    file: *mut c_void,
    kind: Text,
    out: *mut c_void,
    append: Append,
) {
    let Some(file) = handle(file) else {
        return;
    };
    let callbacks = Callbacks { host };
    // SAFETY: guaranteed by the caller
    let kind = unsafe { kind.get() };
    let path = game_media_paths::find_local_art(&callbacks, file, kind);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The host is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_thumbnail_path(
    host: &Host,
    file: *mut c_void,
    fallback_with_image: bool,
    out: *mut c_void,
    append: Append,
) {
    let Some(file) = handle(file) else {
        return;
    };
    let callbacks = Callbacks { host };
    let path = game_media_paths::thumbnail_path(&callbacks, file, fallback_with_image);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The host is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_image_path(
    host: &Host,
    file: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let Some(file) = handle(file) else {
        return;
    };
    let callbacks = Callbacks { host };
    let path = game_media_paths::image_path(&callbacks, file);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The host is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_video_path(
    host: &Host,
    file: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let Some(file) = handle(file) else {
        return;
    };
    let callbacks = Callbacks { host };
    let path = game_media_paths::video_path(&callbacks, file);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The host is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_marquee_path(
    host: &Host,
    file: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let Some(file) = handle(file) else {
        return;
    };
    let callbacks = Callbacks { host };
    let path = game_media_paths::marquee_path(&callbacks, file);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// # Safety
/// The host is valid and its callbacks accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_game_has_any_media(host: &Host, file: *mut c_void) -> bool {
    let Some(file) = handle(file) else {
        return false;
    };
    let callbacks = Callbacks { host };
    game_media_paths::has_any_media(&callbacks, file)
}

/// # Safety
/// The host is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_file_medias(
    host: &Host,
    file: *mut c_void,
    out: *mut c_void,
    add: Append,
) {
    let Some(file) = handle(file) else {
        return;
    };
    let callbacks = Callbacks { host };
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for path in game_media_paths::file_medias(&callbacks, file) {
        add(&path);
    }
}
