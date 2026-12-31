//! The flow of a scrape: progress, fatal errors, game names and the queue of a search handle.

use crate::text::{sink, Append, Text};
use es_utils::scraper_flow::{
    game_name, is_fatal_error, missing_credentials, progress, search_handle_step,
    search_result_step, thread_count, token_fresh, MissingCredentials, Progress, SearchHandleStep,
    SearchResultStep,
};
use std::ffi::c_void;

#[repr(C)]
pub struct ScrapeProgress {
    current: i32,
    percent: i32,
}

#[no_mangle]
pub extern "C" fn es_scraper_progress(total: i32, queued: usize, threads: usize) -> ScrapeProgress {
    let progress: Progress = progress(total, queued, threads);
    ScrapeProgress {
        current: progress.current,
        percent: progress.percent,
    }
}

#[no_mangle]
pub extern "C" fn es_scraper_thread_count(count: i32) -> i32 {
    thread_count(count)
}

#[no_mangle]
pub extern "C" fn es_scraper_fatal_error(status: i32) -> bool {
    is_fatal_error(status)
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_game_name(
    system: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (system, name, mut out) = unsafe { (system.get(), name.get(), sink(out, append)) };
    out(&game_name(system, name));
}

#[no_mangle]
pub extern "C" fn es_scraper_search_handle_step(
    is_finished: bool,
    is_error: bool,
    queued: usize,
    request_status: i32,
    has_results: bool,
) -> SearchHandleStep {
    search_handle_step(is_finished, is_error, queued, request_status, has_results)
}

#[no_mangle]
pub extern "C" fn es_scraper_search_result_step(
    result_count: usize,
    has_media: bool,
) -> SearchResultStep {
    search_result_step(result_count, has_media)
}

#[no_mangle]
pub extern "C" fn es_scraper_token_fresh(now: i64, issued: i64) -> bool {
    token_fresh(now, issued)
}

#[no_mangle]
pub extern "C" fn es_scraper_missing_credentials(is_manual: bool) -> MissingCredentials {
    missing_credentials(is_manual)
}
