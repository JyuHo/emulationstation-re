//! The downloads of the medias of a game.

use crate::scraper_host::ScraperHost;
use crate::text::{sink, Append, Text};
use es_utils::metadata::{from_number, Id};
use es_utils::scraper_medias::{Game, Media, Medias, Progress};
use std::ffi::c_void;

#[repr(C)]
pub struct ScraperMedia {
    /// A `MetaDataId`
    id: u8,
    url: Text,
    format: Text,
    current: Text,
}

/// Where C++ keeps the files of the medias.
#[repr(C)]
pub struct MediaFiles {
    out: *mut c_void,
    give: unsafe extern "C" fn(out: *mut c_void, id: u8, file: Text),
}

impl MediaFiles {
    fn give(&self, id: Id, file: &[u8]) {
        // SAFETY: the function accepts `out`, as `es_scraper_medias_new` and `es_scraper_medias_update` ask for
        unsafe { (self.give)(self.out, id as u8, file.into()) }
    }
}

/// The downloads, and the error that ended them.
pub struct ScraperMedias {
    medias: Medias<'static>,
    error: (i32, Vec<u8>),
}

/// As `AsyncHandleStatus`.
#[repr(u8)]
pub enum MediasStatus {
    Goes,
    Failed,
    Ended,
}

/// The downloads must be given to `es_scraper_medias_free`.
///
/// # Safety
/// The texts and the `count` medias are valid, and `files` accepts its output.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_medias_new(
    host: &'static ScraperHost,
    root: Text,
    game: Text,
    medias: *const ScraperMedia,
    count: usize,
    replaces: bool,
    files: &MediaFiles,
) -> *mut ScraperMedias {
    // SAFETY: guaranteed by the caller
    let (game, medias) = unsafe {
        let medias = match count {
            0 => &[],
            _ => std::slice::from_raw_parts(medias, count),
        };
        let medias: Vec<Media> = medias
            .iter()
            .map(|media| Media {
                id: from_number(usize::from(media.id)).map_or(Id::Image, |field| field.id),
                url: media.url.get(),
                format: media.format.get(),
                current: media.current.get(),
            })
            .collect();
        let (root, path) = (root.get(), game.get());
        (Game { root, path }, medias)
    };
    let mut give = |id: Id, file: &[u8]| files.give(id, file);
    Box::into_raw(Box::new(ScraperMedias {
        medias: Medias::new(host, &game, &medias, replaces, &mut give),
        error: (0, Vec::new()),
    }))
}

/// # Safety
/// The downloads come from `es_scraper_medias_new`, and are not used any more.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_medias_free(medias: *mut ScraperMedias) {
    if !medias.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(medias) });
    }
}

/// Goes on with the downloads.
///
/// # Safety
/// `files` accepts its output.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_medias_update(
    medias: &mut ScraperMedias,
    files: &MediaFiles,
) -> MediasStatus {
    let mut give = |id: Id, file: &[u8]| files.give(id, file);
    match medias.medias.update(&mut give) {
        Progress::Goes => MediasStatus::Goes,
        Progress::Ended => MediasStatus::Ended,
        Progress::Failed(status, text) => {
            medias.error = (status, text);
            MediasStatus::Failed
        }
    }
}

/// Gives what the site said, and its status.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_medias_error(
    medias: &ScraperMedias,
    out: *mut c_void,
    append: Append,
) -> i32 {
    let (status, text) = &medias.error;
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(text) };
    *status
}

/// What is downloaded, for the player. It is always valid.
#[no_mangle]
pub extern "C" fn es_scraper_medias_label(medias: &ScraperMedias) -> Text {
    medias.medias.label().as_bytes().into()
}
