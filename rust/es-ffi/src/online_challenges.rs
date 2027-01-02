//! The challenges with their servers, and what a page shows of the other players

use crate::challenge_ranking::ChallengeOwn;
use crate::online_play_host::OnlinePlayHost;
use crate::text::{sink, Append, Text};
use crate::versus_ranking::{give_ranking, AddRanked, VersusOwnRank};
use es_utils::challenge::Challenge;
use es_utils::online_play::challenges::{self, Folders, Ranking, Source};
use es_utils::online_play::rankings::{Best, BestPlayers, Players};
use es_utils::versus::Versus;
use std::ffi::c_void;

/// See `Folders`
#[repr(C)]
pub struct ChallengeFolders {
    cache: Text,
    player: Text,
    official: Text,
}

/// `add` receives each challenge, that C++ closes with `es_challenge_close`, and its source. `append` receives why the
/// server does not answer.
///
/// # Safety
/// The texts are valid, `add` accepts `out` and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_challenges_load(
    host: &'static OnlinePlayHost,
    folders: &ChallengeFolders,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, challenge: *mut Challenge, source: u8),
    error: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let folders = unsafe {
        Folders {
            cache: folders.cache.get(),
            player: folders.player.get(),
            official: folders.official.get(),
        }
    };
    let list = challenges::load(host, &folders);
    for (challenge, source) in list.challenges {
        let challenge = Box::into_raw(Box::new(challenge));
        // SAFETY: guaranteed by the caller
        unsafe { add(out, challenge, source as u8) }
    }
    // SAFETY: guaranteed by the caller
    unsafe { sink(error, append)(&list.error) };
}

/// Sends the best run that the server does not have, then gives its ranking: `add` receives the scores, the first one
/// first, and `append` what is wrong.
///
/// # Safety
/// The path is valid, `add` accepts `out` and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_challenges_synchronize(
    host: &'static OnlinePlayHost,
    history: Text,
    challenge: &Challenge,
    source: u8,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, player: Text, score: i64, finished: bool),
    error: *mut c_void,
    append: Append,
) -> ChallengeOwn {
    let source = match source {
        0 => Source::Player,
        1 => Source::Official,
        _ => Source::Server,
    };
    // SAFETY: guaranteed by the caller
    let history = unsafe { history.get() };
    let Ranking {
        scores,
        own,
        error: reason,
    } = challenges::synchronize(host, history, challenge, source);
    for score in &scores {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, score.player[..].into(), score.score, score.finished) }
    }
    // SAFETY: guaranteed by the caller
    unsafe { sink(error, append)(&reason) };
    own.into()
}

/// Who waits for each game. To give to `es_versus_close_players`.
#[no_mangle]
pub extern "C" fn es_versus_open_players(host: &'static OnlinePlayHost) -> *mut Players {
    Box::into_raw(Box::new(Players::new(host)))
}

/// True when there is a new answer. `time` is in milliseconds.
#[no_mangle]
pub extern "C" fn es_versus_update_players(players: &mut Players, time: i32) -> bool {
    players.update(time)
}

/// 0 when nobody knows
#[no_mangle]
pub extern "C" fn es_versus_players_of(players: &Players, versus: &Versus) -> u32 {
    players.waiting(&versus.id)
}

/// # Safety
/// `players` comes from `es_versus_open_players` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_versus_close_players(players: *mut Players) {
    if !players.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(players) });
    }
}

/// Asks for the best players of a game. To give to `es_versus_close_best`.
#[no_mangle]
pub extern "C" fn es_versus_open_best(
    host: &'static OnlinePlayHost,
    versus: &Versus,
) -> *mut BestPlayers {
    Box::into_raw(Box::new(BestPlayers::ask(host, &versus.id)))
}

#[repr(u8)]
pub enum BestState {
    Asking,
    Ready,
    Failed,
}

/// When it is ready, `add` receives the players, the first one first. Not to call afterwards.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_update_best(
    best: &mut BestPlayers,
    own: &mut VersusOwnRank,
    out: *mut c_void,
    add: AddRanked,
) -> BestState {
    match best.update() {
        Best::Asking => BestState::Asking,
        Best::Failed => BestState::Failed,
        Best::Ready(ranking) => {
            // SAFETY: guaranteed by the caller
            *own = unsafe { give_ranking(ranking, out, add) };
            BestState::Ready
        }
    }
}

/// # Safety
/// `best` comes from `es_versus_open_best` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_versus_close_best(best: *mut BestPlayers) {
    if !best.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(best) });
    }
}
