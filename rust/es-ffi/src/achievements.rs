//! The games that `RetroAchievements` knows.

use crate::text::{sink, Append, Text, Texts};
use es_utils::achievements::{self, hashes, RunningAchievement};
use es_utils::retro_achievements;
use std::ffi::c_void;

/// Gives the hashes of the official games to `add`, with the numbers of the games.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_achievements_hashes(
    official: Text,
    library: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, game: i32, hash: Text),
) {
    // SAFETY: guaranteed by the caller
    for (hash, game) in unsafe { hashes(official.get(), library.get()) } {
        // SAFETY: guaranteed by the caller; `add` copies the hash
        unsafe { add(out, game, hash[..].into()) }
    }
}

/// `EsRaRunningAchievement` of `es_rust.h`.
#[repr(C)]
pub struct RunningAchievementView {
    id: Text,
    title: Text,
    description: Text,
    points: Text,
    badge_name: Text,
    date_earned: Text,
    date_earned_hardcore: Text,
}

/// Gives the progress of the running game as JSON, or `{}` when there is nothing to show.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_running_json(
    has_progress: bool,
    hardcore: bool,
    won_softcore: i32,
    won_hardcore: i32,
    total: i32,
    achievements: *const RunningAchievementView,
    count: usize,
    out: *mut c_void,
    append: Append,
) {
    let views = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(achievements, count) }
    };
    let achievements: Vec<RunningAchievement> = views
        .iter()
        .map(|view| RunningAchievement {
            // SAFETY: guaranteed by the caller; the views live during this call
            id: unsafe { view.id.get() },
            // SAFETY: guaranteed by the caller
            title: unsafe { view.title.get() },
            // SAFETY: guaranteed by the caller
            description: unsafe { view.description.get() },
            // SAFETY: guaranteed by the caller
            points: unsafe { view.points.get() },
            // SAFETY: guaranteed by the caller
            badge_name: unsafe { view.badge_name.get() },
            // SAFETY: guaranteed by the caller
            date_earned: unsafe { view.date_earned.get() },
            // SAFETY: guaranteed by the caller
            date_earned_hardcore: unsafe { view.date_earned_hardcore.get() },
        })
        .collect();
    let json = achievements::running_json(
        has_progress,
        hardcore,
        won_softcore,
        won_hardcore,
        total,
        &achievements,
    );
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&json) }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_ra_cheevos_active(
    username: Text,
    setting: Text,
    cheevos_id: Text,
    supported: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (username, setting, cheevos_id) =
        unsafe { (username.get(), setting.get(), cheevos_id.get()) };
    achievements::cheevos_active(username, setting, cheevos_id, supported)
}

#[no_mangle]
pub extern "C" fn es_ra_running_refresh_due(id: i32, cached_id: i32, elapsed_seconds: f64) -> bool {
    achievements::running_refresh_due(id, cached_id, elapsed_seconds)
}

#[no_mangle]
pub extern "C" fn es_ra_running_keep_cache(new_id: i32, requested_id: i32, cached_id: i32) -> bool {
    achievements::running_keep_cache(new_id, requested_id, cached_id)
}

#[no_mangle]
pub extern "C" fn es_ra_running_can_show(
    cached_id: i32,
    requested_id: i32,
    achievement_count: usize,
    total: i32,
) -> bool {
    achievements::running_can_show(cached_id, requested_id, achievement_count, total)
}

/// The console at RetroAchievements of the first platform that has one.
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_ra_console_for_platforms(platforms: *const u32, count: usize) -> i32 {
    let platforms = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(platforms, count) }
    };
    retro_achievements::console_for(platforms)
}

/// How the hash of a game file is computed.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_ra_hash_plan(
    console: i32,
    from_zip_contents: bool,
    extension: Text,
) -> u8 {
    // SAFETY: guaranteed by the caller
    retro_achievements::hash_plan(console, from_zip_contents, unsafe { extension.get() }) as u8
}

/// Gives the only non-text file of an extracted archive, if there is exactly one.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_archive_content_file(
    files: Texts,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let files = unsafe { files.get() };
    let found = retro_achievements::archive_content_file(&files);
    if let Some(file) = found {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(file) }
    }
    found.is_some()
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_archive_temp_folder(
    temp: Text,
    file: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (temp, file) = unsafe { (temp.get(), file.get()) };
    let folder = retro_achievements::archive_temp_folder(temp, file);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&folder) }
}

/// False when the login is empty; gives the user agent otherwise.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_user_agent(
    login: Text,
    version: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (login, version) = unsafe { (login.get(), version.get()) };
    let agent = retro_achievements::user_agent(login, version);
    if let Some(agent) = &agent {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(agent) }
    }
    agent.is_some()
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_api_url(
    method: Text,
    login: Text,
    parameters: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (method, login, parameters) = unsafe { (method.get(), login.get(), parameters.get()) };
    let url = retro_achievements::api_url(method, login, parameters);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&url) }
}

/// The player name, or the one of the settings when empty. The result points into the arguments.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_ra_username(given: Text, setting: Text) -> Text {
    // SAFETY: guaranteed by the caller
    retro_achievements::username(unsafe { given.get() }, unsafe { setting.get() }).into()
}
