//! The games that `RetroAchievements` knows.

use crate::text::{sink, Append, Text};
use es_utils::achievements::{self, hashes, RunningAchievement};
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
