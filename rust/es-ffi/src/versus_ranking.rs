//! The ranking of the matches: the news of a match for the server, and the best players

use crate::text::{sink, Append, ByValue, Text};
use es_utils::online::Key;
use es_utils::versus::Versus;
use es_utils::versus_ranking::{self, Own, Ranking, Record, Stage, Standing};
use es_utils::versus_watch::Watch;
use std::ffi::c_void;

#[repr(u8)]
#[derive(Clone, Copy)]
pub enum VersusStage {
    Idle,
    Started,
    Rounds,
}

/// What happened since the start: `append` receives the results, one letter for each match
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_progress(
    watch: &Watch,
    out: *mut c_void,
    append: Append,
) -> VersusStage {
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    let progress = watch.progress();
    append(&progress.results);
    match progress.stage {
        Stage::Idle => VersusStage::Idle,
        Stage::Started => VersusStage::Started,
        Stage::Rounds => VersusStage::Rounds,
    }
}

/// What to send to the server
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_news(
    ticket: Text,
    results: Text,
    ByValue(stage): ByValue<VersusStage>,
    left: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (ticket, results, mut append) = unsafe { (ticket.get(), results.get(), sink(out, append)) };
    let stage = match stage {
        VersusStage::Idle => Stage::Idle,
        VersusStage::Started => Stage::Started,
        VersusStage::Rounds => Stage::Rounds,
    };
    append(&versus_ranking::news(ticket, results, stage, left));
}

#[repr(u8)]
pub enum VersusStandingState {
    Open,
    Over,
    Unknown,
    Wrong,
}

#[repr(C)]
pub struct VersusStanding {
    state: VersusStandingState,
    counted: u32,
    rating: i32,
    change: i32,
}

/// What the server answers to the news
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_standing(answer: Text) -> VersusStanding {
    // SAFETY: guaranteed by the caller
    let standing = versus_ranking::standing(unsafe { answer.get() });
    let (state, gain) = match standing {
        Some(Standing::Open(gain)) => (VersusStandingState::Open, gain),
        Some(Standing::Over(gain)) => (VersusStandingState::Over, gain),
        Some(Standing::Unknown) => (VersusStandingState::Unknown, Default::default()),
        None => (VersusStandingState::Wrong, Default::default()),
    };
    VersusStanding {
        state,
        counted: gain.counted,
        rating: gain.rating,
        change: gain.change,
    }
}

/// Asks for the ranking of a game, and for the place of who has this key. The key can be empty.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_ask_ranking(
    versus: &Versus,
    key: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (key, mut append) = unsafe { (key.get(), sink(out, append)) };
    append(&versus_ranking::question(
        &versus.id,
        Key::read(key).as_ref(),
    ));
}

#[repr(C)]
pub struct VersusRecord {
    rating: i32,
    won: u32,
    lost: u32,
    drawn: u32,
}

impl From<Record> for VersusRecord {
    fn from(record: Record) -> Self {
        VersusRecord {
            rating: record.rating,
            won: record.won,
            lost: record.lost,
            drawn: record.drawn,
        }
    }
}

/// The texts are only valid during the call
#[repr(C)]
pub struct VersusRanked {
    name: Text,
    avatar: Text,
    color: u8,
    record: VersusRecord,
}

#[repr(C)]
pub struct VersusOwnRank {
    /// False for somebody who did not play this game
    known: bool,
    /// From 1, or 0 before enough matches
    place: u32,
    missing: u32,
    record: VersusRecord,
}

pub type AddRanked = unsafe extern "C" fn(out: *mut c_void, player: &VersusRanked);

/// The best players, the first one first. False when it is not an answer of the server.
///
/// # Safety
/// The text is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_ranking(
    answer: Text,
    own: &mut VersusOwnRank,
    out: *mut c_void,
    add: AddRanked,
) -> bool {
    // SAFETY: guaranteed by the caller
    let Some(ranking) = versus_ranking::ranking(unsafe { answer.get() }) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    *own = unsafe { give_ranking(&ranking, out, add) };
    true
}

/// Gives the players and returns the place of this one.
///
/// # Safety
/// `add` accepts `out`.
pub unsafe fn give_ranking(ranking: &Ranking, out: *mut c_void, add: AddRanked) -> VersusOwnRank {
    for player in &ranking.players {
        let player = VersusRanked {
            name: player.name[..].into(),
            avatar: player.avatar[..].into(),
            color: player.color,
            record: player.record.into(),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &player) };
    }
    let Own {
        place,
        missing,
        record,
    } = ranking.own.unwrap_or_default();
    VersusOwnRank {
        known: ranking.own.is_some(),
        place,
        missing,
        record: record.into(),
    }
}
