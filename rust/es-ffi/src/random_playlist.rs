//! The random background playlist of a system.

use crate::text::{sink, Append, Text, Texts};
use es_utils::random_playlist::{self, Kind};
use std::ffi::c_void;

/// The kind of media that a property asks for (`SystemRandomPlaylist::PlaylistType`).
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_random_playlist_type(name: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    Kind::from_name(unsafe { name.get() }) as u8
}

/// Gives the key of the cached paths of a system and a kind.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_random_playlist_key(
    system: Text,
    kind: u8,
    out: *mut c_void,
    append: Append,
) {
    let kind = match kind {
        1 => Kind::Thumbnail,
        2 => Kind::Marquee,
        3 => Kind::Fanart,
        4 => Kind::TitleShot,
        5 => Kind::Video,
        _ => Kind::Image,
    };
    // SAFETY: guaranteed by the caller
    let key = random_playlist::cache_key(unsafe { system.get() }, kind);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&key) }
}

/// The place of the next path that exists, starting at `start`, or -1 when none exists.
///
/// # Safety
/// The list is valid, and `exists` accepts `context` and a text valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_random_playlist_next(
    paths: Texts,
    start: usize,
    context: *mut c_void,
    exists: unsafe extern "C" fn(context: *mut c_void, path: Text) -> bool,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let paths = unsafe { paths.get() };
    let found = random_playlist::next_existing(&paths, start, |path| {
        // SAFETY: guaranteed by the caller
        unsafe { exists(context, path.into()) }
    });
    found
        .and_then(|place| i32::try_from(place).ok())
        .unwrap_or(-1)
}

/// Whether `BindableRandom` still has to ask its playlist for an item.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_random_playlist_cache_needs(cached: Text) -> bool {
    // SAFETY: guaranteed by the caller
    random_playlist::cache_needs_item(unsafe { cached.get() })
}

/// What `BindableRandom` keeps in its cache: the item, or the mark of an empty playlist.
///
/// # Safety
/// The text is valid. The result points into it or is a constant.
#[no_mangle]
pub unsafe extern "C" fn es_random_playlist_cache_store(item: Text) -> Text {
    // SAFETY: guaranteed by the caller
    random_playlist::cache_store(unsafe { item.get() }).into()
}

/// What `BindableRandom::getProperty` returns from its cache: nothing for the mark.
///
/// # Safety
/// The text is valid. The result points into it or is a constant.
#[no_mangle]
pub unsafe extern "C" fn es_random_playlist_cache_value(cached: Text) -> Text {
    // SAFETY: guaranteed by the caller
    random_playlist::cache_value(unsafe { cached.get() }).into()
}
