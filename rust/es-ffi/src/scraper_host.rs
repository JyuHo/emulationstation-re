//! What the scrapers need from the rest of ES.

use crate::disk::changer;
use crate::http::{Log, Logged, Options};
use crate::scraper_result::DateHost;
use crate::text::{append_to_vec, Append, Text};
use es_utils::change::Changer;
use es_utils::genre::Genres;
use es_utils::host::{Level, Request, Sent};
use es_utils::http::AGENT;
use es_utils::scraper_host::{Given, Host};
use es_utils::scraper_result::DateHost as Dates;
use std::ffi::c_void;
use std::time::Duration;

/// The rest of ES, for the scrapers. The functions can be called by any thread.
#[repr(C)]
pub struct ScraperHost {
    log: Log,
    is_on: unsafe extern "C" fn(name: Text) -> bool,
    number: unsafe extern "C" fn(name: Text) -> i32,
    /// In milliseconds
    now: unsafe extern "C" fn() -> i64,
    cookies: unsafe extern "C" fn(out: *mut c_void, Append),
    uses_file_cache: unsafe extern "C" fn() -> bool,
    resize: unsafe extern "C" fn(file: Text, width: i32, height: i32),
    text: unsafe extern "C" fn(name: Text, out: *mut c_void, Append),
    given: unsafe extern "C" fn(what: Given, out: *mut c_void, Append),
    translate: unsafe extern "C" fn(text: Text, out: *mut c_void, Append),
    genres: unsafe extern "C" fn() -> Option<&'static Genres>,
    arcade_name: unsafe extern "C" fn(stem: Text, out: *mut c_void, Append),
    /// In seconds
    time: unsafe extern "C" fn() -> i64,
    date: DateHost,
}

// SAFETY: the functions can be called by any thread, and `date` has no context
unsafe impl Sync for ScraperHost {}

/// What a function of C++ gives.
///
/// # Safety
/// The function gives its text to `append_to_vec`.
unsafe fn given_by(give: impl FnOnce(*mut c_void, Append)) -> Vec<u8> {
    let mut text = Vec::new();
    give((&raw mut text).cast(), append_to_vec);
    text
}

impl Dates for ScraperHost {
    fn date(&self, text: &[u8], format: &[u8]) -> (Vec<u8>, bool) {
        self.date.date(text, format)
    }
}

// The texts are valid for the time of each call, and C++ copies them.
impl Host for ScraperHost {
    fn log(&self, level: Level, text: &[u8]) {
        // SAFETY: see above
        unsafe { (self.log)(level, text.into()) }
    }

    fn is_on(&self, name: &str) -> bool {
        // SAFETY: see above
        unsafe { (self.is_on)(name.as_bytes().into()) }
    }

    fn number(&self, name: &str) -> i32 {
        // SAFETY: see above
        unsafe { (self.number)(name.as_bytes().into()) }
    }

    fn text(&self, name: &str) -> Vec<u8> {
        // SAFETY: see above
        unsafe { given_by(|out, append| (self.text)(name.as_bytes().into(), out, append)) }
    }

    fn given(&self, what: Given) -> Vec<u8> {
        // SAFETY: see above
        unsafe { given_by(|out, append| (self.given)(what, out, append)) }
    }

    fn translate(&self, text: &str) -> Vec<u8> {
        // SAFETY: see above
        unsafe { given_by(|out, append| (self.translate)(text.as_bytes().into(), out, append)) }
    }

    fn genres(&self) -> Option<&Genres> {
        // SAFETY: it has no argument, and the genres stay until the end
        unsafe { (self.genres)() }
    }

    fn arcade_name(&self, stem: &[u8]) -> Vec<u8> {
        // SAFETY: see above
        unsafe { given_by(|out, append| (self.arcade_name)(stem.into(), out, append)) }
    }

    fn time(&self) -> i64 {
        // SAFETY: it has no argument
        unsafe { (self.time)() }
    }

    fn sleep(&self, milliseconds: u32) {
        std::thread::sleep(Duration::from_millis(milliseconds.into()));
    }

    fn now(&self) -> i64 {
        // SAFETY: it has no argument
        unsafe { (self.now)() }
    }

    fn send<'a>(&'a self, request: &Request) -> Box<dyn Sent + 'a> {
        // SAFETY: see above
        let (cookies, use_cache) = unsafe {
            let cookies = given_by(|out, append| (self.cookies)(out, append));
            (cookies, (self.uses_file_cache)())
        };
        let options = Options {
            file: request.file,
            headers: request.headers.iter().map(Vec::as_slice).collect(),
            content: request.content,
            agent: AGENT,
            cookies: &cookies,
            connect_timeout: 10_000,
            is_verified: request.is_verified,
            is_compressed: request.is_compressed,
            is_quiet: request.is_quiet,
            use_cache,
        };
        Box::new(Logged::open(request.address, &options, self.log))
    }

    fn resize(&self, file: &[u8], width: i32, height: i32) {
        // SAFETY: see above
        unsafe { (self.resize)(file.into(), width, height) }
    }

    fn disk(&self) -> Changer<'_> {
        // SAFETY: it has no argument
        changer(unsafe { (self.uses_file_cache)() })
    }
}
