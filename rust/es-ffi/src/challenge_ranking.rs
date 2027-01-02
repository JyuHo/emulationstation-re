//! The ranking of the challenges of ES, on the server of ES-ONLINE

use crate::text::{sink, Append, Text};
use crate::versus::VersusPlayer;
use es_utils::challenge_ranking::{question, ranking, Player, Run};
use es_utils::online::Key;
use std::ffi::c_void;

#[repr(C)]
pub struct ChallengeBest {
    /// 0 when there is none
    score: i64,
    seconds: i64,
    finished: bool,
}

/// Asks for the best scores of a challenge, and gives the best run of a player who has a key
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_ask_ranking(
    id: Text,
    player: &VersusPlayer,
    best: &ChallengeBest,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (id, key, mut append) = unsafe { (id.get(), player.key.get(), sink(out, append)) };
    // SAFETY: guaranteed by the caller
    let (name, avatar) = unsafe { (player.name.get(), player.avatar.get()) };
    let key = Key::read(key);
    let player = key.as_ref().map(|key| Player {
        name,
        key,
        avatar,
        color: player.color,
    });
    let run = Run {
        score: best.score,
        seconds: best.seconds,
        finished: best.finished,
    };
    append(&question(id, player.as_ref(), Some(&run)));
}

#[repr(C)]
pub struct ChallengeOwn {
    /// From 1, or 0 when the server has no score of the player
    place: u32,
    score: i64,
}

impl From<Option<(u32, i64)>> for ChallengeOwn {
    fn from(own: Option<(u32, i64)>) -> Self {
        let (place, score) = own.unwrap_or_default();
        ChallengeOwn { place, score }
    }
}

/// The best scores, the first one first. False when it is not an answer of the server.
///
/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_ranking(
    answer: Text,
    own: &mut ChallengeOwn,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, player: Text, score: i64, finished: bool),
) -> bool {
    // SAFETY: guaranteed by the caller
    let Some(ranking) = ranking(unsafe { answer.get() }) else {
        return false;
    };
    for line in &ranking.players {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, line.name[..].into(), line.score, line.finished) };
    }
    *own = ranking.own.into();
    true
}
