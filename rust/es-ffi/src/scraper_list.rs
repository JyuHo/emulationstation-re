//! The scrape of a whole list of games in the background.

use crate::scraper_host::ScraperHost;
use crate::scraper_sites::{sites, with_result, SiteQuery, SiteResult};
use crate::text::{append_to_vec, sink, Append, ByValue, Text};
use es_utils::metadata::Id;
use es_utils::scraper::Kind;
use es_utils::scraper_list::{is_running, start, stop, stop_and_wait, Games};
use es_utils::scraper_search_run::Found;
use es_utils::scraper_sites::Query;
use std::ffi::c_void;

/// Receives a query, that is only valid during the call.
type Ask = unsafe extern "C" fn(out: *mut c_void, query: &SiteQuery);

/// The games of the list, by their places. `list` is given to each function.
#[repr(C)]
pub struct ScrapeGames {
    list: *mut c_void,
    count: usize,
    name: unsafe extern "C" fn(list: *mut c_void, game: usize, out: *mut c_void, Append),
    query: unsafe extern "C" fn(list: *mut c_void, game: usize, out: *mut c_void, Ask),
    root: unsafe extern "C" fn(list: *mut c_void, game: usize, out: *mut c_void, Append),
    field: unsafe extern "C" fn(list: *mut c_void, game: usize, id: u8, *mut c_void, Append),
    replaces: unsafe extern "C" fn(list: *mut c_void, game: usize) -> bool,
    keep: unsafe extern "C" fn(list: *mut c_void, game: usize, found: &SiteResult),
    keep_nothing: unsafe extern "C" fn(list: *mut c_void, game: usize),
    show: unsafe extern "C" fn(list: *mut c_void, title: Text, game: Text, percent: i32),
    fail: unsafe extern "C" fn(list: *mut c_void, text: Text),
    end: unsafe extern "C" fn(list: *mut c_void, text: Text),
    free: unsafe extern "C" fn(list: *mut c_void),
}

// SAFETY: the functions can be called by any thread, one at a time
unsafe impl Send for ScrapeGames {}

/// # Safety
/// `out` is a `&mut dyn FnMut(&Query)`, and the query is valid.
unsafe extern "C" fn ask_site(out: *mut c_void, query: &SiteQuery) {
    // SAFETY: guaranteed by the caller
    unsafe { (*out.cast::<&mut dyn FnMut(&Query)>())(&query.get()) }
}

// All the functions accept `list` until `free`. The texts are valid for the time of each call, and
// `append_to_vec` accepts a vector.
impl Games for ScrapeGames {
    fn count(&self) -> usize {
        self.count
    }

    fn name(&self, game: usize) -> Vec<u8> {
        let mut name = Vec::new();
        // SAFETY: see above
        unsafe { (self.name)(self.list, game, (&raw mut name).cast(), append_to_vec) };
        name
    }

    fn query(&self, game: usize, mut ask: &mut dyn FnMut(&Query)) {
        // SAFETY: see above
        unsafe { (self.query)(self.list, game, (&raw mut ask).cast(), ask_site) }
    }

    fn root(&self, game: usize) -> Vec<u8> {
        let mut root = Vec::new();
        // SAFETY: see above
        unsafe { (self.root)(self.list, game, (&raw mut root).cast(), append_to_vec) };
        root
    }

    fn field(&self, game: usize, id: Id) -> Vec<u8> {
        let mut text = Vec::new();
        let out = (&raw mut text).cast();
        // SAFETY: see above
        unsafe { (self.field)(self.list, game, id as u8, out, append_to_vec) };
        text
    }

    fn replaces(&self, game: usize) -> bool {
        // SAFETY: see above
        unsafe { (self.replaces)(self.list, game) }
    }

    fn keep(&self, game: usize, found: &Found) {
        // SAFETY: see above
        with_result(found, |found| unsafe {
            (self.keep)(self.list, game, found);
        });
    }

    fn keep_nothing(&self, game: usize) {
        // SAFETY: see above
        unsafe { (self.keep_nothing)(self.list, game) }
    }

    fn show(&self, title: &[u8], game: &[u8], percent: i32) {
        // SAFETY: see above
        unsafe { (self.show)(self.list, title.into(), game.into(), percent) }
    }

    fn fail(&self, text: &[u8]) {
        // SAFETY: see above
        unsafe { (self.fail)(self.list, text.into()) }
    }

    fn end(&self, text: &[u8]) {
        // SAFETY: see above
        unsafe { (self.end)(self.list, text.into()) }
    }
}

impl Drop for ScrapeGames {
    fn drop(&mut self) {
        // SAFETY: see above
        unsafe { (self.free)(self.list) }
    }
}

/// Starts the scrape, unless another one goes on. Gives nothing, or why it cannot start, for the player.
/// The list is freed once the scrape is over, whatever happens.
///
/// # Safety
/// The functions of the games accept their list, from any thread, until it is freed; `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scrape_start(
    host: &'static ScraperHost,
    kind: ByValue<Kind>,
    games: ScrapeGames,
    out: *mut c_void,
    append: Append,
) {
    if let Err(error) = start(host, sites(host), kind.0, Box::new(games)) {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(&error) }
    }
}

#[no_mangle]
pub extern "C" fn es_scrape_is_running() -> bool {
    is_running()
}

#[no_mangle]
pub extern "C" fn es_scrape_stop() {
    stop();
}

#[no_mangle]
pub extern "C" fn es_scrape_stop_and_wait() {
    stop_and_wait();
}
