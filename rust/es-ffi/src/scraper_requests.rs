//! The requests of the scrapers.

use crate::text::{append_to_vec, sink, Append, ByValue, Text};
use es_utils::metadata::{from_number, Id};
use es_utils::scraper_requests::{
    effective_status, extension, finished_path, is_resized, media_request, place, resize_size,
    resolve_plan, save_path, smaller, Asked, Dependencies, ResolveAction, ResolveHost, Step, Tries,
};
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_scraper_tries(ByValue(asked): ByValue<Asked>) -> Tries {
    Tries::new(asked)
}

/// What to do before looking at the answer. `now`: in milliseconds.
#[no_mangle]
pub extern "C" fn es_scraper_wait(tries: &mut Tries, now: i64) -> Step {
    tries.wait(now)
}

/// `retry_after`: what the site says, in seconds, or nothing.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_next(
    tries: &mut Tries,
    now: i64,
    status: i32,
    retry_after: Text,
) -> Step {
    // SAFETY: guaranteed by the caller
    tries.next(now, status, unsafe { retry_after.get() })
}

/// Gives the address of a media and the header to send with it, or an empty one.
///
/// # Safety
/// The texts are valid, and `give` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_media_request(
    url: Text,
    file: Text,
    width: i32,
    height: i32,
    out: *mut c_void,
    give: unsafe extern "C" fn(*mut c_void, Text, Text),
) {
    // SAFETY: guaranteed by the caller
    let request = unsafe { media_request(url.get(), file.get(), width, height) };
    let referer = request.referer.unwrap_or_default();
    // SAFETY: guaranteed by the caller
    unsafe { give(out, request.url[..].into(), referer[..].into()) };
}

/// The extension of the files of a type, or nothing if it is not known.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_extension(content_type: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let extension = extension(unsafe { content_type.get() });
    extension.unwrap_or_default().as_bytes().into()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_is_resized(file: Text) -> bool {
    // SAFETY: guaranteed by the caller
    is_resized(unsafe { file.get() })
}

/// Changes `most` to the new size of a picture, and says whether it has one.
#[no_mangle]
pub extern "C" fn es_scraper_smaller(
    width: i32,
    height: i32,
    most_width: &mut i32,
    most_height: &mut i32,
) -> bool {
    let size = smaller((width, height), (*most_width, *most_height));
    if let Some(size) = size {
        (*most_width, *most_height) = size;
    }
    size.is_some()
}

#[repr(C)]
pub struct MediaPlace {
    folder: Text,
    suffix: Text,
    label: Text,
    is_resized: bool,
}

/// `id`: a `MetaDataId`.
#[no_mangle]
pub extern "C" fn es_scraper_media_place(id: usize) -> MediaPlace {
    let place = place(from_number(id).map_or(Id::Image, |field| field.id));
    MediaPlace {
        folder: place.folder.as_bytes().into(),
        suffix: place.suffix.as_bytes().into(),
        label: place.label.as_bytes().into(),
        is_resized: place.is_resized,
    }
}

/// Gives the folder of a media and its path, in the folder of its system. `id`: a `MetaDataId`.
///
/// # Safety
/// The texts are valid, and both appends accept their output.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_save_path(
    root: Text,
    game_path: Text,
    id: usize,
    extension: Text,
    folder_out: *mut c_void,
    folder_append: Append,
    path_out: *mut c_void,
    path_append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (root, game_path, extension) = unsafe { (root.get(), game_path.get(), extension.get()) };
    let id = from_number(id).map_or(Id::Image, |field| field.id);
    let (folder, path) = save_path(root, game_path, id, extension);
    // SAFETY: guaranteed by the caller
    unsafe {
        folder_append(folder_out, folder.as_ptr(), folder.len());
        path_append(path_out, path.as_ptr(), path.len());
    }
}

/// Gives the new name of a downloaded media when its type is known and differs from its extension. False: it
/// keeps its name.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_finished_path(
    current: Text,
    content_type: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let found = finished_path(unsafe { current.get() }, unsafe { content_type.get() });
    match found {
        Some(path) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&path) };
            true
        }
        None => false,
    }
}

/// The largest sizes of a media after the settings. 0 means that the side is free.
///
/// # Safety
/// The output pointers are valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_resize_size(
    id: usize,
    width: i32,
    height: i32,
    out_width: *mut i32,
    out_height: *mut i32,
) {
    let id = from_number(id).map_or(Id::Image, |field| field.id);
    let (width, height) = resize_size(id, width, height);
    // SAFETY: guaranteed by the caller
    unsafe {
        *out_width = width;
        *out_height = height;
    }
}

#[repr(C)]
pub struct ResolveEntry {
    id: u8,
    url: Text,
    format: Text,
}

#[repr(C)]
pub struct ResolveActionItem {
    kind: u8,
    id: u8,
    path: Text,
    url: Text,
}

struct Host {
    host: *mut c_void,
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    current: unsafe extern "C" fn(*mut c_void, u8, *mut c_void, Append),
    save_media_path: unsafe extern "C" fn(*mut c_void, u8, Text, *mut c_void, Append),
}

impl ResolveHost for Host {
    fn current(&mut self, id: Id) -> Vec<u8> {
        let mut out: Vec<u8> = Vec::new();
        // SAFETY: the callback accepts the host and copies into `out`
        unsafe { (self.current)(self.host, id as u8, (&raw mut out).cast(), append_to_vec) };
        out
    }

    fn exists(&mut self, path: &[u8]) -> bool {
        // SAFETY: the callback only reads the text during the call
        unsafe { (self.exists)(self.host, path.into()) }
    }

    fn save_path(&mut self, id: Id, extension: &[u8]) -> Vec<u8> {
        let mut out: Vec<u8> = Vec::new();
        // SAFETY: the callback accepts the host and copies into `out`
        unsafe {
            (self.save_media_path)(
                self.host,
                id as u8,
                extension.into(),
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        out
    }
}

/// What to do with the medias of a result, in the order of its fields.
///
/// # Safety
/// The texts and list are valid, the host callbacks accept `host`, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_resolve_plan(
    kept_name: Text,
    entries: *const ResolveEntry,
    count: usize,
    overwrite_setting: bool,
    overwrite_search: bool,
    host: *mut c_void,
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    current: unsafe extern "C" fn(*mut c_void, u8, *mut c_void, Append),
    save_media_path: unsafe extern "C" fn(*mut c_void, u8, Text, *mut c_void, Append),
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &ResolveActionItem),
) {
    // SAFETY: guaranteed by the caller
    let kept_name = unsafe { kept_name.get() };
    let entries = if count == 0 {
        &[]
    } else {
        // SAFETY: the caller gives `count` entries
        unsafe { std::slice::from_raw_parts(entries, count) }
    };
    let mut ids = Vec::with_capacity(entries.len());
    let mut urls = Vec::with_capacity(entries.len());
    let mut formats = Vec::with_capacity(entries.len());
    for entry in entries {
        // SAFETY: guaranteed by the caller
        let (url, format) = unsafe { (entry.url.get(), entry.format.get()) };
        ids.push(from_number(usize::from(entry.id)).map_or(Id::Image, |field| field.id));
        urls.push(url);
        formats.push(format);
    }
    let pairs: Vec<_> = ids
        .iter()
        .copied()
        .zip(urls)
        .zip(formats)
        .map(|((id, url), format)| (id, url, format))
        .collect();
    let mut host = Host {
        host,
        exists,
        current,
        save_media_path,
    };
    let actions = resolve_plan(
        kept_name,
        &pairs,
        overwrite_setting,
        overwrite_search,
        &mut host,
    );
    for action in &actions {
        let (kind, id, path, url): (u8, u8, &[u8], &[u8]) = match action {
            ResolveAction::SetName(name) => (0, 0, name, b""),
            ResolveAction::Set { id, path } => (1, *id as u8, path, b""),
            ResolveAction::Download { id, url, path } => (2, *id as u8, path, url),
        };
        let item = ResolveActionItem {
            kind,
            id,
            path: path.into(),
            url: url.into(),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &item) };
    }
}

#[no_mangle]
pub extern "C" fn es_scraper_dependencies_new() -> *mut Dependencies {
    Box::into_raw(Box::new(Dependencies::new()))
}

/// # Safety
/// The dependencies come from `es_scraper_dependencies_new` and are not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_dependencies_free(dependencies: *mut Dependencies) {
    if !dependencies.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(dependencies) });
    }
}

/// # Safety
/// The dependencies and texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_dependencies_add(
    dependencies: &mut Dependencies,
    id: Text,
    url: Text,
) {
    // SAFETY: guaranteed by the caller
    let (id, url) = unsafe { (id.get(), url.get()) };
    dependencies.add(id, url);
}

/// Stores the answer to the current request. True when it is the main answer, which is looked at
/// before the dependencies that it names.
///
/// # Safety
/// The dependencies and text are valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_dependencies_store(
    dependencies: &mut Dependencies,
    body: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    dependencies.store(unsafe { body.get() })
}

/// Takes the next dependency to ask. False when there is none left and the main answer can be processed.
///
/// # Safety
/// The dependencies are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_dependencies_next(
    dependencies: &mut Dependencies,
    out: *mut c_void,
    append: Append,
) -> bool {
    match dependencies.take_next() {
        Some(url) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&url) };
            true
        }
        None => false,
    }
}

/// Gives the answer that this id gave, or nothing.
///
/// # Safety
/// The dependencies and text are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_dependencies_response(
    dependencies: &Dependencies,
    id: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let id = unsafe { id.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(dependencies.response(id)) }
}

/// The status with the not found codes of a site.
#[no_mangle]
pub extern "C" fn es_scraper_effective_status(status: i32, is_not_found: bool) -> i32 {
    effective_status(status, is_not_found)
}
