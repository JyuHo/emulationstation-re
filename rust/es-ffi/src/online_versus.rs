//! The pages of Versus, the opponent, the ranking and the challenges.

use crate::settings_page::Label;
use crate::text::{sink, Append, ByValue, Text};
use es_utils::online_versus as page;
use es_utils::online_versus::{
    ChallengeRow, ChallengeTable, RankingFormat, RankingMove, RankingOwn, RankingState, ScoreInfo,
    ScoreOutcome, VersusActionInfo, VersusActionKind, VersusChoose, VersusCursor, VersusState,
};
use std::ffi::c_void;

/// # Safety
/// `can_play` points to `count` bytes and `places` to `count` places.
#[no_mangle]
pub unsafe extern "C" fn es_online_versus_order(
    can_play: *const u8,
    count: usize,
    places: *mut usize,
) {
    let can_play = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(can_play, count) }
    };
    let places = if count == 0 {
        &mut []
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts_mut(places, count) }
    };
    for (out, place) in places.iter_mut().zip(page::versus_order(can_play)) {
        *out = place;
    }
}

#[no_mangle]
pub extern "C" fn es_online_versus_move(
    cursor: VersusCursor,
    x: i32,
    y: i32,
    game_count: usize,
    action_count: usize,
) -> VersusCursor {
    page::versus_move(cursor, x, y, game_count, action_count)
}

#[no_mangle]
pub extern "C" fn es_online_versus_choose(
    cursor: VersusCursor,
    action_count: usize,
) -> VersusChoose {
    page::versus_choose(cursor, action_count)
}

#[no_mangle]
pub extern "C" fn es_online_versus_back_closes(in_actions: bool, game_count: usize) -> bool {
    page::versus_back_closes(in_actions, game_count)
}

#[no_mangle]
pub extern "C" fn es_online_versus_first(game: usize) -> usize {
    page::versus_first(game)
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_versus_file_name(
    cartridge: Text,
    first_game: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (cartridge, first_game) = unsafe { (cartridge.get(), first_game.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&page::versus_file_name(cartridge, first_game)) }
}

#[no_mangle]
pub extern "C" fn es_online_versus_state(files_right: bool, waiting_count: i32) -> VersusState {
    page::versus_state(files_right, waiting_count)
}

#[no_mangle]
pub extern "C" fn es_online_versus_nobody() -> Label {
    page::versus_nobody().into()
}

#[repr(C)]
pub struct ActionView {
    kind: VersusActionKind,
    name: Label,
    details: Label,
}

impl From<&VersusActionInfo> for ActionView {
    fn from(action: &VersusActionInfo) -> Self {
        Self {
            kind: action.kind,
            name: action.name.into(),
            details: action.details.into(),
        }
    }
}

type AddAction = unsafe extern "C" fn(out: *mut c_void, action: *const ActionView);

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_versus_actions(
    has_game: bool,
    files_right: bool,
    files_different: bool,
    is_waiting: bool,
    out: *mut c_void,
    add: AddAction,
) {
    for action in page::versus_actions(has_game, files_right, files_different, is_waiting) {
        let view = ActionView::from(&action);
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) }
    }
}

#[no_mangle]
pub extern "C" fn es_online_opponent_patience() -> i32 {
    page::OPPONENT_PATIENCE
}

#[no_mangle]
pub extern "C" fn es_online_opponent_time(time: i32, delta: i32) -> i32 {
    page::opponent_time(time, delta)
}

#[no_mangle]
pub extern "C" fn es_online_opponent_left(time: i32) -> i32 {
    page::opponent_left(time)
}

#[no_mangle]
pub extern "C" fn es_online_opponent_seconds(left: i32) -> i32 {
    page::opponent_seconds(left)
}

#[no_mangle]
pub extern "C" fn es_online_opponent_will_play(will_play: bool, x: i32) -> bool {
    page::opponent_will_play(will_play, x)
}

#[no_mangle]
pub extern "C" fn es_online_opponent_accepts(will_play: bool) -> bool {
    page::opponent_accepts(will_play)
}

#[no_mangle]
pub extern "C" fn es_online_opponent_connection(ping: i32) -> Label {
    page::opponent_connection(ping).into()
}

#[no_mangle]
pub extern "C" fn es_online_opponent_title(is_coop: bool) -> Label {
    page::opponent_title(is_coop).into()
}

#[no_mangle]
pub extern "C" fn es_online_ranking_move(
    game: usize,
    first: usize,
    x: i32,
    y: i32,
    game_count: usize,
    player_count: usize,
) -> RankingMove {
    page::ranking_move(game, first, x, y, game_count, player_count)
}

#[no_mangle]
pub extern "C" fn es_online_ranking_first(player_count: usize, requested: usize) -> usize {
    page::ranking_first(player_count, requested)
}

#[no_mangle]
pub extern "C" fn es_online_ranking_empty(ByValue(state): ByValue<RankingState>) -> Label {
    page::ranking_empty(state).into()
}

#[no_mangle]
pub extern "C" fn es_online_ranking_own(
    known: bool,
    ByValue(state): ByValue<RankingState>,
) -> RankingOwn {
    page::ranking_own(known, state)
}

#[no_mangle]
pub extern "C" fn es_online_ranking_unplayed() -> Label {
    page::ranking_unplayed().into()
}

#[no_mangle]
pub extern "C" fn es_online_ranking_rules() -> Label {
    page::ranking_rules().into()
}

#[no_mangle]
pub extern "C" fn es_online_ranking_format(ByValue(format): ByValue<RankingFormat>) -> Label {
    page::ranking_format(format).into()
}

#[no_mangle]
pub extern "C" fn es_online_ranking_color(color: usize, color_count: usize) -> usize {
    page::ranking_color(color, color_count)
}

#[no_mangle]
pub extern "C" fn es_online_challenges_table(
    is_ranked: bool,
    is_official: bool,
    error_empty: bool,
    has_scores: bool,
    runs_empty: bool,
) -> ChallengeTable {
    page::challenge_table(is_ranked, is_official, error_empty, has_scores, runs_empty)
}

#[repr(C)]
pub struct ChallengeRunView {
    time: Text,
    score: Text,
    counts: bool,
}

#[repr(C)]
pub struct ChallengeScoreView {
    player: Text,
    score: i64,
    shown: Text,
}

#[repr(C)]
pub struct ChallengeRowView {
    rank: Text,
    name: Text,
    score: Text,
    is_player: bool,
}

impl From<&ChallengeRow> for ChallengeRowView {
    fn from(row: &ChallengeRow) -> Self {
        Self {
            rank: row.rank.as_slice().into(),
            name: row.name.as_slice().into(),
            score: row.score.as_slice().into(),
            is_player: row.is_player,
        }
    }
}

type AddRow = unsafe extern "C" fn(out: *mut c_void, row: *const ChallengeRowView);

/// # Safety
/// `runs` points to `count` valid runs, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_challenge_runs(
    runs: *const ChallengeRunView,
    count: usize,
    out: *mut c_void,
    add: AddRow,
) {
    let runs = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(runs, count) }
    };
    let runs = runs.iter().map(|run| {
        // SAFETY: guaranteed by the caller
        let time = unsafe { run.time.get() };
        // SAFETY: guaranteed by the caller
        let score = unsafe { run.score.get() };
        (time, score, run.counts)
    });
    for row in page::challenge_runs(runs) {
        let view = ChallengeRowView::from(&row);
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) }
    }
}

/// # Safety
/// The scores and texts are valid, and both callbacks accept their outputs.
#[no_mangle]
pub unsafe extern "C" fn es_online_challenge_server_rows(
    scores: *const ChallengeScoreView,
    count: usize,
    player: Text,
    rank_out: *mut c_void,
    append_rank: Append,
    out: *mut c_void,
    add: AddRow,
) {
    let scores = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(scores, count) }
    };
    // SAFETY: guaranteed by the caller
    let player = unsafe { player.get() };
    let scores = scores.iter().map(|score| {
        // SAFETY: guaranteed by the caller
        let player = unsafe { score.player.get() };
        // SAFETY: guaranteed by the caller
        let shown = unsafe { score.shown.get() };
        (player, score.score, shown)
    });
    let (rows, rank) = page::challenge_server_ranking(scores, player);
    for row in &rows {
        let view = ChallengeRowView::from(row);
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) }
    }
    // SAFETY: guaranteed by the caller
    unsafe { sink(rank_out, append_rank)(&rank) }
}

/// # Safety
/// The scores and texts are valid, and both callbacks accept their outputs.
#[no_mangle]
pub unsafe extern "C" fn es_online_challenge_official_rows(
    scores: *const ChallengeScoreView,
    count: usize,
    own_place: u32,
    own_shown: Text,
    has_profile: bool,
    profile_name: Text,
    rank_out: *mut c_void,
    append_rank: Append,
    out: *mut c_void,
    add: AddRow,
) {
    let scores = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(scores, count) }
    };
    // SAFETY: guaranteed by the caller
    let (own_shown, profile_name) = unsafe { (own_shown.get(), profile_name.get()) };
    let scores = scores.iter().map(|score| {
        // SAFETY: guaranteed by the caller
        let player = unsafe { score.player.get() };
        // SAFETY: guaranteed by the caller
        let shown = unsafe { score.shown.get() };
        (player, shown)
    });
    let profile = has_profile.then_some(profile_name);
    let (rows, rank) = page::challenge_official_ranking(scores, own_place, own_shown, profile);
    for row in &rows {
        let view = ChallengeRowView::from(row);
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) }
    }
    // SAFETY: guaranteed by the caller
    unsafe { sink(rank_out, append_rank)(&rank) }
}

type AddIndex = unsafe extern "C" fn(out: *mut c_void, index: usize);

/// # Safety
/// `is_player` points to `count` bytes, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_challenge_visible(
    is_player: *const u8,
    count: usize,
    out: *mut c_void,
    add: AddIndex,
) {
    let is_player = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(is_player, count) }
    };
    let flags: Vec<bool> = is_player.iter().map(|flag| *flag != 0).collect();
    for index in page::challenge_visible(&flags) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, index) }
    }
}

/// # Safety
/// `shown` points to `count` valid places.
#[no_mangle]
pub unsafe extern "C" fn es_online_challenges_move(
    cursor: usize,
    x: i32,
    y: i32,
    shown: *const usize,
    count: usize,
) -> i64 {
    let shown = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(shown, count) }
    };
    page::challenge_move(cursor, x, y, shown).map_or(-1, |index| index as i64)
}

#[no_mangle]
pub extern "C" fn es_online_challenge_has_score(runs_count: usize, first_counts: bool) -> bool {
    page::challenge_has_score(runs_count, first_counts)
}

#[no_mangle]
pub extern "C" fn es_online_challenge_should_sync(is_ranked: bool, already_ranked: bool) -> bool {
    page::challenge_should_sync(is_ranked, already_ranked)
}

#[no_mangle]
pub extern "C" fn es_online_versus_score(won: u32, lost: u32, drawn: u32) -> ScoreInfo {
    page::versus_score(won, lost, drawn)
}

#[no_mangle]
pub extern "C" fn es_online_versus_score_text(ByValue(outcome): ByValue<ScoreOutcome>) -> Label {
    page::versus_score_text(outcome).into()
}
