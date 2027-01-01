//! What the pages and the windows of `RomM` say, and how a device is paired.

use crate::settings_page::Label;
use crate::text::{sink, Append, ByValue, Text};
use es_utils::romm_medias::MEDIAS;
use es_utils::romm_page::{self as page, Answer, Pace, Pairing};
use std::ffi::c_void;

#[repr(C)]
pub struct MediaInfo {
    key: Text,
    label: Label,
    /// Of `MetaDataId`.
    field: i32,
    folder: Text,
    old_setting: Text,
    suffix: Text,
    is_image_only: bool,
    can_be_image: bool,
}

/// Gives the medias, in the order of `Romm::Media`. The texts are constants.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_medias(
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &MediaInfo),
) {
    for media in &MEDIAS {
        let info = MediaInfo {
            key: media.key.as_bytes().into(),
            label: media.label.into(),
            field: media.field as i32,
            folder: media.folder.as_bytes().into(),
            old_setting: media.old_setting.as_bytes().into(),
            suffix: media.suffix.as_bytes().into(),
            is_image_only: media.is_image_only,
            can_be_image: media.can_be_image,
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &info) };
    }
}

/// `scopes`: what the server allows. `is_refused`: it refused the last play time.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_about_play_time(scopes: Text, is_refused: bool) -> Label {
    // SAFETY: guaranteed by the caller
    page::about_play_time(unsafe { scopes.get() }, is_refused).into()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_about_saves(scopes: Text) -> Label {
    // SAFETY: guaranteed by the caller
    page::about_saves(unsafe { scopes.get() }).into()
}

/// How many games the file of a system has.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_count_games(library: Text) -> usize {
    // SAFETY: guaranteed by the caller
    page::count_games(unsafe { library.get() })
}

/// The size of the cache of the medias and its limit, that is the highest number if there is none.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_cache_use(
    used: u64,
    limit: u64,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(page::cache_use(used, (limit != u64::MAX).then_some(limit)).as_bytes());
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_short_name(
    name: Text,
    longest: usize,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    out(&page::short_name(name, longest));
}

/// What follows "DOWNLOADING FROM ROMM". `percent` is negative and `expected` is 0 if they are not known.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_progress(
    name: Text,
    percent: i32,
    bytes: u64,
    expected: u64,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    out(&page::progress(name, percent, bytes, expected));
}

/// Changes how often the server is asked, and says whether to ask again.
#[no_mangle]
pub extern "C" fn es_romm_pairing_follow(
    pace: &mut Pace,
    ByValue(answer): ByValue<Answer>,
) -> Pairing {
    pace.follow(answer)
}
