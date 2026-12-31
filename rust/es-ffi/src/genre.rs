//! The genres of games.

use crate::text::{sink, Append, Text, Texts};
use es_utils::genre::Genres;
use es_utils::os::OsStrExt;
use std::ffi::{c_void, OsStr};
use std::path::Path;

#[repr(C)]
pub struct Names {
    id: i32,
    parent_id: i32,
    /// In English, French, German, Spanish, Portuguese and Japanese.
    names: [Text; 6],
}

/// Reads the file, and gives each genre to `add`. Null if the file is not right: `append` receives why.
///
/// # Safety
/// The path is valid, `add` accepts `out`, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_genres_open(
    file: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, genre: &Names),
    error: *mut c_void,
    append: Append,
) -> *mut Genres {
    // SAFETY: guaranteed by the caller
    let (path, mut error) = unsafe { (file.get(), sink(error, append)) };
    let genres = match Genres::read(Path::new(OsStr::from_bytes(path))) {
        Ok(genres) => genres,
        Err(text) => {
            error(text.as_bytes());
            return std::ptr::null_mut();
        }
    };
    for genre in &genres.list {
        let names = Names {
            id: genre.id,
            parent_id: genre.parent_id,
            names: genre.names.each_ref().map(|name| (&**name).into()),
        };
        // SAFETY: guaranteed by the caller; `add` copies the names
        unsafe { add(out, &names) }
    }
    Box::into_raw(Box::new(genres))
}

/// # Safety
/// `genres` comes from `es_genres_open` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_genres_close(genres: *mut Genres) {
    if !genres.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(genres) });
    }
}

/// The id of a genre, or 0.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_genres_find(genres: Option<&Genres>, name: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    genres.and_then(|genres| genres.find(name)).unwrap_or(0)
}

/// Gives the sorted ids of the genres of a text, separated by `,`.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_genres_find_all(
    genres: Option<&Genres>,
    names: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (names, mut out) = unsafe { (names.get(), sink(out, append)) };
    let ids = genres.map(|genres| genres.find_all(names));
    let ids: Vec<_> = ids.iter().flatten().map(i32::to_string).collect();
    out(ids.join(",").as_bytes());
}

/// The language of the names of a genre, from the locale of ES: 0 for English, 1 for French, 2 for Portuguese, 3 for
/// German, 4 for Spanish and 5 for Japanese.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_genre_locale(language: Text) -> usize {
    // SAFETY: guaranteed by the caller
    es_utils::genre::locale(unsafe { language.get() })
}

/// Which of the six names to show, in the order English, French, German, Spanish, Portuguese and Japanese.
///
/// # Safety
/// The list has six valid texts.
#[no_mangle]
pub unsafe extern "C" fn es_genre_pick(locale: usize, names: Texts) -> usize {
    // SAFETY: guaranteed by the caller
    let names = unsafe { names.get() };
    let Ok(names) = <[&[u8]; 6]>::try_from(names) else {
        return 0;
    };
    es_utils::genre::pick(locale, &names)
}
