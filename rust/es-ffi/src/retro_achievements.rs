//! The answers of the RetroAchievements API.

use crate::text::{sink, Append, Text};
use es_utils::retro_achievements::{
    self, Achievement, Game, Rank, RecentAchievement, RecentGame, Summary,
};
use std::ffi::c_void;

/// # Safety
/// `append` accepts `out`.
unsafe fn give(value: &[u8], out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(value) };
}

/// # Safety
/// `json` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_ra_game_parse(json: Text) -> *mut Game {
    // SAFETY: guaranteed by the caller
    let json = unsafe { json.get() };
    retro_achievements::parse_game(json)
        .map_or(std::ptr::null_mut(), |game| Box::into_raw(Box::new(game)))
}

/// # Safety
/// `game` comes from [`es_ra_game_parse`], or is null.
#[no_mangle]
pub unsafe extern "C" fn es_ra_game_free(game: *mut Game) {
    if !game.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(game) });
    }
}

/// # Safety
/// `game` comes from [`es_ra_game_parse`].
#[no_mangle]
pub unsafe extern "C" fn es_ra_game_int(game: *const Game, field: u32) -> i32 {
    // SAFETY: guaranteed by the caller
    let game = unsafe { &*game };
    match field {
        0 => game.id,
        1 => game.console_id,
        2 => game.forum_topic_id,
        3 => game.flags,
        4 => game.num_achievements,
        5 => game.num_awarded_to_user,
        6 => game.num_awarded_to_user_hardcore,
        _ => 0,
    }
}

/// # Safety
/// `game` comes from [`es_ra_game_parse`], and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_game_text(
    game: *const Game,
    field: u32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let game = unsafe { &*game };
    let text: &[u8] = match field {
        0 => &game.title,
        1 => &game.image_icon,
        2 => &game.image_title,
        3 => &game.image_ingame,
        4 => &game.image_box_art,
        5 => &game.publisher,
        6 => &game.developer,
        7 => &game.genre,
        8 => &game.released,
        9 => &game.console_name,
        10 => &game.num_distinct_players_casual,
        11 => &game.num_distinct_players_hardcore,
        12 => &game.user_completion,
        13 => &game.user_completion_hardcore,
        _ => b"",
    };
    give(text, out, append);
}

/// # Safety
/// `game` comes from [`es_ra_game_parse`].
#[no_mangle]
pub unsafe extern "C" fn es_ra_game_achievements_count(game: *const Game) -> usize {
    // SAFETY: guaranteed by the caller
    unsafe { &*game }.achievements.len()
}

fn achievement(game: &Game, index: usize) -> Option<&Achievement> {
    game.achievements.get(index)
}

/// # Safety
/// `game` comes from [`es_ra_game_parse`].
#[no_mangle]
pub unsafe extern "C" fn es_ra_game_achievement_display_order(
    game: *const Game,
    index: usize,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let game = unsafe { &*game };
    achievement(game, index).map_or(0, |item| item.display_order)
}

/// # Safety
/// `game` comes from [`es_ra_game_parse`], and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_game_achievement_text(
    game: *const Game,
    index: usize,
    field: u32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let game = unsafe { &*game };
    let text: &[u8] = match achievement(game, index) {
        Some(item) => match field {
            0 => &item.id,
            1 => &item.num_awarded,
            2 => &item.num_awarded_hardcore,
            3 => &item.title,
            4 => &item.description,
            5 => &item.points,
            6 => &item.true_ratio,
            7 => &item.author,
            8 => &item.date_modified,
            9 => &item.date_created,
            10 => &item.badge_name,
            11 => &item.date_earned,
            12 => &item.date_earned_hardcore,
            _ => b"",
        },
        None => b"",
    };
    give(text, out, append);
}

/// # Safety
/// `json` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_parse(json: Text) -> *mut Summary {
    // SAFETY: guaranteed by the caller
    let json = unsafe { json.get() };
    retro_achievements::parse_summary(json).map_or(std::ptr::null_mut(), |summary| {
        Box::into_raw(Box::new(summary))
    })
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`], or is null.
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_free(summary: *mut Summary) {
    if !summary.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(summary) });
    }
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`].
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_recently_played_count(summary: *const Summary) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe { &*summary }.recently_played_count
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`], and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_text(
    summary: *const Summary,
    field: u32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let summary = unsafe { &*summary };
    let text: &[u8] = match field {
        0 => &summary.member_since,
        1 => &summary.rich_presence_msg,
        2 => &summary.last_game_id,
        3 => &summary.contrib_count,
        4 => &summary.contrib_yield,
        5 => &summary.total_true_points,
        6 => &summary.total_softcore_points,
        7 => &summary.total_points,
        8 => &summary.permissions,
        9 => &summary.untracked,
        10 => &summary.id,
        11 => &summary.user_wall_active,
        12 => &summary.motto,
        13 => &summary.rank,
        14 => &summary.total_ranked,
        15 => &summary.points,
        16 => &summary.user_pic,
        17 => &summary.status,
        _ => b"",
    };
    give(text, out, append);
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`].
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_recently_played_count_items(
    summary: *const Summary,
) -> usize {
    // SAFETY: guaranteed by the caller
    unsafe { &*summary }.recently_played.len()
}

fn recent_game(summary: &Summary, index: usize) -> Option<&RecentGame> {
    summary.recently_played.get(index)
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`], and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_recent_game_text(
    summary: *const Summary,
    index: usize,
    field: u32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let summary = unsafe { &*summary };
    let text: &[u8] = match recent_game(summary, index) {
        Some(item) => match field {
            0 => &item.game_id,
            1 => &item.console_id,
            2 => &item.console_name,
            3 => &item.title,
            4 => &item.image_icon,
            5 => &item.last_played,
            6 => &item.my_vote,
            _ => b"",
        },
        None => b"",
    };
    give(text, out, append);
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`].
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_award_count(summary: *const Summary) -> usize {
    // SAFETY: guaranteed by the caller
    unsafe { &*summary }.awarded.len()
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`], and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_award_key(
    summary: *const Summary,
    index: usize,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let summary = unsafe { &*summary };
    let key: &[u8] = summary.awarded.get(index).map_or(b"", |award| &award.0);
    give(key, out, append);
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`].
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_award_int(
    summary: *const Summary,
    index: usize,
    field: u32,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let summary = unsafe { &*summary };
    let Some((_, item)) = summary.awarded.get(index) else {
        return 0;
    };
    match field {
        0 => item.num_possible_achievements,
        1 => item.possible_score,
        2 => item.num_achieved,
        3 => item.score_achieved,
        4 => item.num_achieved_hardcore,
        5 => item.score_achieved_hardcore,
        _ => 0,
    }
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`].
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_recent_achievements_game_count(
    summary: *const Summary,
) -> usize {
    // SAFETY: guaranteed by the caller
    unsafe { &*summary }.recent_achievements.len()
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`], and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_recent_achievements_game_key(
    summary: *const Summary,
    index: usize,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let summary = unsafe { &*summary };
    let key: &[u8] = summary
        .recent_achievements
        .get(index)
        .map_or(b"", |game| &game.0);
    give(key, out, append);
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`].
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_recent_achievements_count(
    summary: *const Summary,
    game: usize,
) -> usize {
    // SAFETY: guaranteed by the caller
    let summary = unsafe { &*summary };
    summary
        .recent_achievements
        .get(game)
        .map_or(0, |game| game.1.len())
}

fn recent_achievement(summary: &Summary, game: usize, index: usize) -> Option<&RecentAchievement> {
    summary
        .recent_achievements
        .get(game)
        .and_then(|game| game.1.get(index))
}

/// # Safety
/// `summary` comes from [`es_ra_summary_parse`], and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_summary_recent_achievement_text(
    summary: *const Summary,
    game: usize,
    index: usize,
    field: u32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let summary = unsafe { &*summary };
    let text: &[u8] = match recent_achievement(summary, game, index) {
        Some(item) => match field {
            0 => &item.id,
            1 => &item.game_id,
            2 => &item.game_title,
            3 => &item.description,
            4 => &item.points,
            5 => &item.badge_name,
            6 => &item.is_awarded,
            7 => &item.date_awarded,
            8 => &item.hardcore_achieved,
            _ => b"",
        },
        None => b"",
    };
    give(text, out, append);
}

/// # Safety
/// `json` is valid, the output pointers can be written and `append` accepts `rank`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_rank_parse(
    json: Text,
    score: *mut i32,
    softcore_score: *mut i32,
    total_ranked: *mut i32,
    rank: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let json = unsafe { json.get() };
    let Some(Rank {
        score: read_score,
        softcore_score: read_softcore,
        rank: read_rank,
        total_ranked: read_total,
    }) = retro_achievements::parse_rank(json)
    else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe {
        *score = read_score;
        *softcore_score = read_softcore;
        *total_ranked = read_total;
    }
    give(&read_rank, rank, append);
    true
}

/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ra_login_parse(
    json: Text,
    fallback: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (json, fallback) = unsafe { (json.get(), fallback.get()) };
    let (is_right, text) = retro_achievements::parse_login(json, fallback);
    give(&text, out, append);
    is_right
}
