//! The requests of the scrapers.

use crate::text::{Append, ByValue, Text};
use es_utils::metadata::{from_number, Id};
use es_utils::scraper_requests::{
    is_resized, media_request, place, save_path, smaller, Asked, Step, Tries,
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
