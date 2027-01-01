//! The queries over the genres of games.

use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::genre::Genres;
use es_utils::genre_query::{self, LocaleCache};
use std::ffi::c_void;

/// `EsGenresHost` of `es_rust_genre_query.h`.
#[repr(C)]
pub struct Host {
    context: *mut c_void,
    genre_ids: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append),
    find_genre: unsafe extern "C" fn(*mut c_void, i32) -> *mut c_void,
    genre_id: unsafe extern "C" fn(*mut c_void, *mut c_void) -> i32,
    genre_parent: unsafe extern "C" fn(*mut c_void, *mut c_void) -> *mut c_void,
    genre_names: unsafe extern "C" fn(*mut c_void, *mut c_void, i32, *mut c_void, Append),
    language: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
}

fn collect(
    callback: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    context: *mut c_void,
) -> Vec<u8> {
    let mut out = Vec::new();
    // SAFETY: the callback appends a text to `out` before returning and keeps no pointer to it.
    unsafe { callback(context, (&raw mut out).cast(), append_to_vec) };
    out
}

struct Callbacks<'a> {
    host: &'a Host,
}

// SAFETY of the calls: every callback only uses its handles during the call and copies a text into
// the output before returning; the text passed to it is valid during the call.
impl genre_query::Host for Callbacks<'_> {
    type Genre = *mut c_void;
    type Game = *mut c_void;

    fn genre_ids(&self, game: *mut c_void) -> Vec<u8> {
        let mut out = Vec::new();
        // SAFETY: guaranteed by the host
        unsafe {
            (self.host.genre_ids)(
                self.host.context,
                game,
                (&raw mut out).cast(),
                append_to_vec,
            );
        }
        out
    }

    fn find_genre(&self, id: i32) -> Option<*mut c_void> {
        // SAFETY: guaranteed by the host
        let found = unsafe { (self.host.find_genre)(self.host.context, id) };
        Some(found).filter(|genre| !genre.is_null())
    }

    fn genre_id(&self, genre: *mut c_void) -> i32 {
        // SAFETY: guaranteed by the host
        unsafe { (self.host.genre_id)(self.host.context, genre) }
    }

    fn parent(&self, genre: *mut c_void) -> Option<*mut c_void> {
        // SAFETY: guaranteed by the host
        let parent = unsafe { (self.host.genre_parent)(self.host.context, genre) };
        Some(parent).filter(|parent| !parent.is_null())
    }

    fn names(&self, genre: *mut c_void) -> [Vec<u8>; 6] {
        std::array::from_fn(|language| {
            let mut out = Vec::new();
            // SAFETY: guaranteed by the host; `append` copies into `out`.
            unsafe {
                (self.host.genre_names)(
                    self.host.context,
                    genre,
                    language as i32,
                    (&raw mut out).cast(),
                    append_to_vec,
                );
            }
            out
        })
    }
}

fn language(host: &Host) -> Vec<u8> {
    collect(host.language, host.context)
}

/// The locale of the genre names, shared by the localized name of a genre and the localized strings of
/// ids, as the static `locale` of `GameGenre.cpp`.
static LOCALE: LocaleCache = LocaleCache::new();

/// `Genres::init` gives each genre its parent and the parent its children.
///
/// # Safety
/// The genres are valid, and `link` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_genres_links(
    genres: Option<&Genres>,
    out: *mut c_void,
    link: unsafe extern "C" fn(*mut c_void, usize, usize, bool),
) {
    let Some(genres) = genres else {
        return;
    };
    for found in genre_query::links(&genres.list) {
        // SAFETY: guaranteed by the caller
        unsafe { link(out, found.child, found.parent, found.add_child) };
    }
}

/// The ids of the filters of a game, each one given to `append`.
///
/// # Safety
/// The host is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_genres_filters_names(
    host: &Host,
    game: *mut c_void,
    out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { host };
    let names = genre_query::filters_names(&callbacks, game);
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    for name in names {
        out(&name);
    }
}

/// `Genres::genreExists(int)`.
///
/// # Safety
/// The host is valid.
#[no_mangle]
pub unsafe extern "C" fn es_genre_exists(host: &Host, id: i32) -> bool {
    genre_query::exists(&Callbacks { host }, id)
}

/// `Genres::genreExists(MetaDataList*, int)`.
///
/// # Safety
/// The host is valid.
#[no_mangle]
pub unsafe extern "C" fn es_genre_exists_for_game(host: &Host, game: *mut c_void, id: i32) -> bool {
    genre_query::exists_for_game(&Callbacks { host }, game, id)
}

/// `Genres::genreStringFromIds`.
///
/// # Safety
/// The host and the texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_genre_string_from_ids(
    host: &Host,
    ids: Texts,
    localized: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let ids = unsafe { ids.get() };
    let callbacks = Callbacks { host };
    let result = genre_query::string_from_ids(&callbacks, &ids, localized, || {
        LOCALE.get(|| language(host))
    });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&result) }
}

/// `Genres::fromGenreName`.
///
/// # Safety
/// The host is valid and the text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_genre_from_name(
    genres: Option<&Genres>,
    host: &Host,
    name: Text,
) -> *mut c_void {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    genre_query::from_name(genres, &Callbacks { host }, name).unwrap_or(std::ptr::null_mut())
}

/// The field of `GameGenre::getLocalizedName`, from the six names given in order. The language is only
/// read on the first call, and kept for the next ones.
///
/// # Safety
/// The host is valid and `names` points to six valid texts.
#[no_mangle]
pub unsafe extern "C" fn es_genre_localized_index(host: &Host, names: *const Text) -> u32 {
    let names = if names.is_null() {
        return 0;
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(names, 6) }
    };
    // SAFETY: guaranteed by the caller
    let slices: [&[u8]; 6] = std::array::from_fn(|index| unsafe { names[index].get() });
    let locale = LOCALE.get(|| language(host));
    genre_query::localized_index(locale, &slices) as u32
}
