//! The challenges: their definitions, the referee that follows a game, and the runs of the player.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::challenge::{read, Challenge, Period};
use es_utils::challenge_history::{add, entries, mark_sent, now, rivals};
use es_utils::challenge_run::Goal;
use es_utils::challenge_watch::{free_port, Messages, Watch};
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// `add` receives each right definition, that C++ closes with `es_challenge_close`, and `error` why the others are wrong.
///
/// # Safety
/// The text is valid, `add` accepts `out` and `append` accepts `errors`.
#[no_mangle]
pub unsafe extern "C" fn es_challenges_read(
    json: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, challenge: *mut Challenge),
    errors: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (json, mut error) = unsafe { (json.get(), sink(errors, append)) };
    for challenge in read(json) {
        match challenge {
            // SAFETY: guaranteed by the caller
            Ok(challenge) => unsafe { add(out, Box::into_raw(Box::new(challenge))) },
            Err(why) => error(why.as_bytes()),
        }
    }
}

/// # Safety
/// `challenge` comes from `es_challenges_read` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_close(challenge: *mut Challenge) {
    if !challenge.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(challenge) });
    }
}

/// The texts are valid until the challenge is closed.
#[repr(C)]
pub struct Info {
    id: Text,
    name: Text,
    description: Text,
    genre: Text,
    system: Text,
    core: Text,
    end: Text,
    /// The score is a time in hundredths of a second, and the lowest one is the best
    timed: bool,
}

#[no_mangle]
pub extern "C" fn es_challenge_info(challenge: &Challenge) -> Info {
    Info {
        id: challenge.id[..].into(),
        name: challenge.name[..].into(),
        description: challenge.description[..].into(),
        genre: challenge.genre[..].into(),
        system: challenge.system[..].into(),
        core: challenge.core[..].into(),
        end: challenge.end[..].into(),
        timed: challenge.rules.goal == Goal::Fastest,
    }
}

/// The names of the files of the game
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_games(
    challenge: &Challenge,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    challenge.games.iter().for_each(|game| append(game));
}

/// The MD5 of the files that can be played
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_hashes(
    challenge: &Challenge,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    challenge.hashes.iter().for_each(|hash| append(hash));
}

/// The options of the core
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_options(
    challenge: &Challenge,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, key: Text, value: Text),
) {
    for (key, value) in &challenge.options {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, key[..].into(), value[..].into()) }
    }
}

/// 0 when it can be played now, 1 when it is not started, 2 when it is over. `days` is what is left, or -1.
#[no_mangle]
pub extern "C" fn es_challenge_period(challenge: &Challenge, days: &mut i64) -> u8 {
    let (state, left) = match challenge.period(now().div_euclid(86_400)) {
        Period::Running(left) => (0, left.unwrap_or(-1)),
        Period::Coming(left) => (1, left),
        Period::Over => (2, -1),
    };
    *days = left;
    state
}

/// A port for the commands of `RetroArch`, or 0
#[no_mangle]
pub extern "C" fn es_challenge_port() -> u16 {
    free_port().unwrap_or(0)
}

/// Follows the game that is going to start. Gives null when it cannot.
///
/// # Safety
/// The texts and the list are valid.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_watch(
    challenge: &Challenge,
    port: u16,
    scores: List<i64>,
    started: Text,
    continued: Text,
    settings: Text,
    rank: Text,
) -> *mut Watch {
    // SAFETY: guaranteed by the caller
    let (scores, messages) = unsafe {
        let messages = Messages {
            started: started.get().to_vec(),
            continued: continued.get().to_vec(),
            settings: settings.get().to_vec(),
            rank: rank.get().to_vec(),
        };
        (scores.get().to_vec(), messages)
    };
    let watch = Watch::start(challenge, port, scores, messages);
    watch.map_or(std::ptr::null_mut(), |watch| Box::into_raw(Box::new(watch)))
}

/// What happened in a session
#[repr(C)]
pub struct Session {
    /// How many runs there were, and how many count
    runs: usize,
    valid: usize,
    /// The best score that counts
    best: i64,
    /// False when the memory of the game could not be read
    readable: bool,
    /// False when the history could not be written
    saved: bool,
}

/// Ends what `es_challenge_watch` started, and adds the runs to the history
///
/// # Safety
/// `watch` comes from `es_challenge_watch` and is not used afterwards. The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_finish(
    watch: *mut Watch,
    challenge: &Challenge,
    history: Text,
) -> Session {
    // SAFETY: guaranteed by the caller
    let (watch, history) = unsafe { (Box::from_raw(watch), history.get()) };
    let outcome = watch.finish();
    let valid = || outcome.runs.iter().filter(|run| run.refused.is_none());
    Session {
        runs: outcome.runs.len(),
        valid: valid().count(),
        best: valid()
            .map(|run| run.score)
            .max_by_key(|&score| challenge.rules.goal.worth(score))
            .unwrap_or(0),
        readable: outcome.readable,
        saved: add(path(history), &challenge.id, &outcome.runs, now()).is_ok(),
    }
}

/// Ends what `es_challenge_watch` started, for a game that did not start: nothing is written
///
/// # Safety
/// `watch` comes from `es_challenge_watch` and is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_abandon(watch: *mut Watch) {
    // SAFETY: guaranteed by the caller
    unsafe { Box::from_raw(watch) }.finish();
}

/// For the lists, that only need to know which score is the best
fn goal(timed: bool) -> Goal {
    if timed {
        Goal::Fastest
    } else {
        Goal::Highest
    }
}

fn path(name: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(name))
}

/// The texts are only valid during the call that gives the run.
#[repr(C)]
pub struct RunInfo {
    key: Text,
    refused: Text,
    time: i64,
    score: i64,
    seconds: i64,
    finished: bool,
    sent: bool,
}

/// The runs of a challenge, best first; the ones that do not count are at the end
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_runs(
    history: Text,
    id: Text,
    timed: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, run: &RunInfo),
) {
    // SAFETY: guaranteed by the caller
    let (history, id) = unsafe { (history.get(), id.get()) };
    for entry in entries(path(history), id, goal(timed)) {
        let run = RunInfo {
            key: entry.key[..].into(),
            refused: entry.refused[..].into(),
            time: entry.time,
            score: entry.score,
            seconds: entry.seconds,
            finished: entry.finished,
            sent: entry.sent,
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &run) }
    }
}

/// Remembers that the server has this run
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_sent(history: Text, key: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (history, key) = unsafe { (history.get(), key.get()) };
    mark_sent(path(history), key).is_ok()
}

/// The ranking that a server gives, best first. False when it cannot be read.
///
/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_challenge_scores(
    json: Text,
    timed: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, player: Text, score: i64, finished: bool),
) -> bool {
    // SAFETY: guaranteed by the caller
    let Ok(list) = rivals(unsafe { json.get() }, goal(timed)) else {
        return false;
    };
    for rival in list {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, rival.player[..].into(), rival.score, rival.finished) }
    }
    true
}
