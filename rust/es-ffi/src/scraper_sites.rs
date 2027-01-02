//! The searches of the games on the sites.

use crate::list::List;
use crate::scraper_host::ScraperHost;
use crate::scraper_medias::MediasStatus;
use crate::text::{append_to_vec, sink, Append, ByValue, Text};
use es_utils::scraper::Kind;
use es_utils::scraper_medias::Progress;
use es_utils::scraper_search_run::{Found, Search};
use es_utils::scraper_sites::{supports, GameFile, Query, Sites};
use std::ffi::c_void;
use std::sync::OnceLock;

/// The functions of `EsSiteFile`, that are only used while a search starts.
#[repr(C)]
pub struct SiteFile {
    game: *mut c_void,
    is_list: unsafe extern "C" fn(game: *mut c_void) -> bool,
    first_of_list: unsafe extern "C" fn(game: *mut c_void, out: *mut c_void, Append) -> bool,
    md5: unsafe extern "C" fn(path: Text, is_in_archive: bool, out: *mut c_void, Append),
    keep_md5: unsafe extern "C" fn(game: *mut c_void, md5: Text),
}

// The functions accept the game, as `es_site_search_start` asks for. The texts are valid for the time of each call.
impl GameFile for SiteFile {
    fn is_list(&self) -> bool {
        // SAFETY: see above
        unsafe { (self.is_list)(self.game) }
    }

    fn first_of_list(&self) -> Option<Vec<u8>> {
        let mut file = Vec::new();
        // SAFETY: see above; `append_to_vec` accepts a vector
        let has_file =
            unsafe { (self.first_of_list)(self.game, (&raw mut file).cast(), append_to_vec) };
        has_file.then_some(file)
    }

    fn md5(&self, path: &[u8], is_in_archive: bool) -> Vec<u8> {
        let mut md5 = Vec::new();
        // SAFETY: see above; `append_to_vec` accepts a vector
        unsafe {
            (self.md5)(
                path.into(),
                is_in_archive,
                (&raw mut md5).cast(),
                append_to_vec,
            )
        };
        md5
    }

    fn keep_md5(&self, md5: &[u8]) {
        // SAFETY: see above
        unsafe { (self.keep_md5)(self.game, md5.into()) }
    }
}

#[repr(C)]
pub struct SiteQuery {
    is_manual: bool,
    typed: Text,
    path: Text,
    display_name: Text,
    name: Text,
    stored_name: Text,
    md5: Text,
    crc: Text,
    /// The `PlatformId` of its system
    platforms: List<u32>,
    file: SiteFile,
}

impl SiteQuery {
    /// # Safety
    /// The texts, the platforms and the functions are valid as long as the query is used.
    pub unsafe fn get(&self) -> Query<'_> {
        // SAFETY: guaranteed by the caller
        unsafe {
            Query {
                is_manual: self.is_manual,
                typed: self.typed.get(),
                path: self.path.get(),
                display_name: self.display_name.get(),
                name: self.name.get(),
                stored_name: self.stored_name.get(),
                md5: self.md5.get(),
                crc: self.crc.get(),
                platforms: self.platforms.get(),
                file: &self.file,
            }
        }
    }
}

#[repr(C)]
pub struct SiteField {
    /// A `MetaDataId`
    id: u8,
    value: Text,
}

#[repr(C)]
pub struct SiteMedia {
    /// A `MetaDataId`
    id: u8,
    url: Text,
    format: Text,
}

/// The texts are only valid during the call that gives the result.
#[repr(C)]
pub struct SiteResult {
    scraper: Text,
    keeps_game: bool,
    fields: *const SiteField,
    field_count: usize,
    medias: *const SiteMedia,
    media_count: usize,
    p2k: Text,
    kept_name: Text,
}

/// A game that was found, as C++ reads it.
pub fn with_result(found: &Found, give: impl FnOnce(&SiteResult)) {
    let fields = found.fields.iter().map(|(id, value)| SiteField {
        id: *id as u8,
        value: value[..].into(),
    });
    let fields: Vec<_> = fields.collect();
    let medias = found.medias.iter().map(|(id, url, format)| SiteMedia {
        id: *id as u8,
        url: url[..].into(),
        format: format[..].into(),
    });
    let medias: Vec<_> = medias.collect();
    let result = SiteResult {
        scraper: found.scraper.as_bytes().into(),
        keeps_game: found.keeps_game,
        fields: fields.as_ptr(),
        field_count: fields.len(),
        medias: medias.as_ptr(),
        media_count: medias.len(),
        p2k: found.p2k[..].into(),
        kept_name: found.kept_name[..].into(),
    };
    give(&result);
}

/// A search that goes on.
pub struct SiteSearch(Search<'static>);

pub fn sites(host: &'static ScraperHost) -> &'static Sites<'static> {
    static SITES: OnceLock<Sites> = OnceLock::new();
    SITES.get_or_init(|| Sites::new(host))
}

/// Whether a site knows the games of a system.
///
/// # Safety
/// The texts and the platforms are valid.
#[no_mangle]
pub unsafe extern "C" fn es_site_supports(
    kind: ByValue<Kind>,
    system: Text,
    platforms: List<u32>,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { supports(kind.0, system.get(), platforms.get()) }
}

/// How many games the site lets us look for at the same time. -1 if it refuses, with what it said.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_site_threads(
    host: &'static ScraperHost,
    kind: ByValue<Kind>,
    out: *mut c_void,
    append: Append,
) -> i32 {
    sites(host).threads(kind.0).unwrap_or_else(|error| {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(&error) };
        -1
    })
}

/// Starts a search, that must be given to `es_site_search_free`. Nothing if it cannot start, with the text for the player.
///
/// # Safety
/// The texts, the platforms and the functions of the query are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_site_search_start(
    host: &'static ScraperHost,
    kind: ByValue<Kind>,
    query: &SiteQuery,
    out: *mut c_void,
    append: Append,
) -> Option<Box<SiteSearch>> {
    // SAFETY: guaranteed by the caller
    let query = unsafe { query.get() };
    match sites(host).search(kind.0, &query) {
        Ok(search) => Some(Box::new(SiteSearch(search))),
        Err(error) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&error) };
            None
        }
    }
}

#[no_mangle]
pub extern "C" fn es_site_search_free(_search: Option<Box<SiteSearch>>) {}

#[no_mangle]
pub extern "C" fn es_site_search_update(search: &mut SiteSearch) -> MediasStatus {
    match search.0.update() {
        Progress::Goes => MediasStatus::Goes,
        Progress::Ended => MediasStatus::Ended,
        Progress::Failed(..) => MediasStatus::Failed,
    }
}

/// Gives what the site said, and its status.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_site_search_error(
    search: &SiteSearch,
    out: *mut c_void,
    append: Append,
) -> i32 {
    let Progress::Failed(status, text) = search.0.progress() else {
        return 0;
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(text) };
    *status
}

/// Gives the games that were found, one by one.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_site_search_results(
    search: &SiteSearch,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, result: &SiteResult),
) {
    // SAFETY: guaranteed by the caller; `add` copies what it is given
    let give = |found: &Found| with_result(found, |result| unsafe { add(out, result) });
    search.0.found().iter().for_each(give);
}
