//! The matches on the internet: a search, the meeting of both players, and what the server hears of their match.

use crate::online_play_host::{game_of, game_pointer, OnlinePlayHost, VersusProgress};
use crate::text::{sink, Append, Text};
use crate::versus::{give_opponent, SetOpponent};
use es_utils::online_play::agreement::{self, Joined, Match};
use es_utils::online_play::news::Reporter;
use es_utils::online_play::search::{Found, Search};
use es_utils::online_play::wait::{Reply, Screen, Wait};
use es_utils::online_play::{server, Reason};
use es_utils::versus::Versus;
use es_utils::versus_room::Code;
use es_utils::versus_watch::Watch;
use std::ffi::c_void;
use std::sync::Arc;
use std::time::Duration;

/// Removes the player who has this key from the server. `append` receives why it did not, or nothing.
///
/// # Safety
/// The key is valid and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_forget_player(
    host: &'static OnlinePlayHost,
    key: Text,
    error: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (key, mut append) = unsafe { (key.get(), sink(error, append)) };
    append(&server::forget(host, key).err().unwrap_or_default());
}

/// Puts the player on another key, with their ranking. `append` receives why it did not, or nothing.
///
/// # Safety
/// The keys are valid and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_replace_key(
    host: &'static OnlinePlayHost,
    old: Text,
    new: Text,
    error: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (old, new, mut append) = unsafe { (old.get(), new.get(), sink(error, append)) };
    append(&server::replace(host, old, new).err().unwrap_or_default());
}

type AddVersus = unsafe extern "C" fn(out: *mut c_void, versus: *mut Versus);

/// The games that ES can play between two players, by their names. Each one must be given to `es_versus_close`.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_load(
    host: &'static OnlinePlayHost,
    out: *mut c_void,
    add: AddVersus,
) {
    for versus in agreement::load(host) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, Box::into_raw(Box::new(versus))) }
    }
}

/// What both players agreed on, or why not. The texts are only valid during the call that gives it.
#[repr(C)]
pub struct VersusMeeting {
    /// Null without a match. To give to `es_versus_close_match`
    found: *mut Match,
    /// The definition of the host, for who joins, or null. To give to `es_versus_close`
    versus: *mut Versus,
    /// Of who joins, or null
    game: *mut c_void,
    nickname: Text,
    password: Text,
    ticket: Text,
    error: Text,
    /// When the files are not the same
    question: Text,
    ping: u16,
    /// Where the game goes on this computer, or where the `RetroArch` of the host listens
    port: u16,
    /// Of the match to join, or 0
    room_port: u16,
}

type SetMeeting = unsafe extern "C" fn(out: *mut c_void, meeting: &VersusMeeting);

/// # Safety
/// `set` accepts `out`.
unsafe fn give(
    found: Option<(Match, Option<Versus>)>,
    texts: [&[u8]; 3],
    ping: u16,
    game: *mut c_void,
    out: *mut c_void,
    set: SetMeeting,
) {
    let [ticket, error, question] = texts.map(Text::from);
    let empty = Text::from(&b""[..]);
    let mut meeting = VersusMeeting {
        found: std::ptr::null_mut(),
        versus: std::ptr::null_mut(),
        game,
        nickname: empty,
        password: empty,
        ticket,
        error,
        question,
        ping,
        port: 0,
        room_port: 0,
    };
    if let Some((found, versus)) = found {
        // the texts stay where they are in the box
        let found = Box::leak(Box::new(found));
        meeting.nickname = found.nickname[..].into();
        meeting.password = found.password[..].into();
        meeting.port = found.port;
        meeting.room_port = found.guest.as_ref().map_or(0, |(port, _)| *port);
        meeting.versus = versus.map_or(std::ptr::null_mut(), |versus| {
            Box::into_raw(Box::new(versus))
        });
        meeting.found = found;
    }
    // SAFETY: guaranteed by the caller; `set` copies the texts
    unsafe { set(out, &meeting) }
}

/// Waits for who types the code.
///
/// # Safety
/// The texts are valid, the functions of `progress` accept its context, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_host(
    host: &'static OnlinePlayHost,
    versus: &Versus,
    game: *mut c_void,
    path: Text,
    code: Text,
    seconds: u32,
    progress: &VersusProgress,
    out: *mut c_void,
    set: SetMeeting,
) {
    // SAFETY: guaranteed by the caller
    let (path, code) = unsafe { (path.get(), Code::read(code.get())) };
    let (Some(game), Some(code)) = (game_of(game, path), code) else {
        return;
    };
    let patience = Duration::from_secs(seconds.into());
    let found = agreement::host(host, versus, &game, &code, patience, progress);
    let (found, error) = split(found);
    let found = found.map(|found| (found, None));
    // SAFETY: guaranteed by the caller
    unsafe { give(found, [b"", &error, b""], 0, std::ptr::null_mut(), out, set) }
}

fn split<T>(result: Result<T, Reason>) -> (Option<T>, Reason) {
    match result {
        Ok(found) => (Some(found), Reason::new()),
        Err(reason) => (None, reason),
    }
}

/// Looks for the match of a code. The host waits until `es_versus_accept`.
///
/// # Safety
/// As for `es_versus_host`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_join(
    host: &'static OnlinePlayHost,
    code: Text,
    seconds: u32,
    progress: &VersusProgress,
    out: *mut c_void,
    set: SetMeeting,
) {
    // SAFETY: guaranteed by the caller
    let Some(code) = Code::read(unsafe { code.get() }) else {
        return;
    };
    let patience = Duration::from_secs(seconds.into());
    let Joined {
        found,
        game,
        error,
        question,
    } = agreement::join(host, &code, patience, progress);
    let found = found.map(|(found, versus)| (found, Some(versus)));
    let game = game_pointer(game.as_ref());
    // SAFETY: guaranteed by the caller
    unsafe { give(found, [b"", &error, &question], 0, game, out, set) }
}

/// Tells the host that both games can start.
#[no_mangle]
pub extern "C" fn es_versus_accept(found: &Match) {
    found.accept();
}

/// # Safety
/// `found` comes from a `VersusMeeting` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_versus_close_match(found: *mut Match) {
    if !found.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(found) });
    }
}

/// A search of a page. The one in the background can have it too.
pub struct VersusSearch(Arc<Search>);

/// Gives null without a game. To give to `es_versus_close_search`.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_open_search(
    host: &'static OnlinePlayHost,
    versus: &Versus,
    game: *mut c_void,
    path: Text,
) -> *mut VersusSearch {
    // SAFETY: guaranteed by the caller
    let Some(game) = game_of(game, unsafe { path.get() }) else {
        return std::ptr::null_mut();
    };
    let search = Search::new(host, Arc::new(versus.clone()), game);
    Box::into_raw(Box::new(VersusSearch(Arc::new(search))))
}

/// # Safety
/// `search` comes from `es_versus_open_search` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_versus_close_search(search: *mut VersusSearch) {
    if !search.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(search) });
    }
}

/// # Safety
/// `set` accepts `out`.
unsafe fn give_found(found: Result<Found, Reason>, out: *mut c_void, set: SetMeeting) {
    let (found, error) = split(found);
    let (ticket, ping) = found
        .as_ref()
        .map_or((Vec::new(), 0), |found| (found.ticket.clone(), found.ping));
    let found = found.map(|found| (found.met, found.versus));
    let texts = [&ticket[..], &error, b""];
    // SAFETY: guaranteed by the caller
    unsafe { give(found, texts, ping, std::ptr::null_mut(), out, set) }
}

/// The whole search: when an opponent does not accept, looks for another one.
///
/// # Safety
/// The functions of `progress` accept its context, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_run_search(
    search: &VersusSearch,
    progress: &VersusProgress,
    out: *mut c_void,
    set: SetMeeting,
) {
    // SAFETY: guaranteed by the caller
    unsafe { give_found(search.0.run(progress), out, set) }
}

/// Waits for the opponent to accept too. False when there is no match: `append` receives why, or
/// nothing when they are gone.
///
/// # Safety
/// The functions of `progress` accept its context, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_accept_opponent(
    search: &VersusSearch,
    progress: &VersusProgress,
    error: *mut c_void,
    append: Append,
) -> bool {
    let (is_there, reason) = split(search.0.accept(progress));
    // SAFETY: guaranteed by the caller
    unsafe { sink(error, append)(&reason) };
    is_there == Some(true)
}

/// Once both have accepted. The game can have changed since the start of the search.
///
/// # Safety
/// The path is valid, the functions of `progress` accept its context, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_meet_opponent(
    search: &VersusSearch,
    game: *mut c_void,
    path: Text,
    progress: &VersusProgress,
    out: *mut c_void,
    set: SetMeeting,
) {
    // SAFETY: guaranteed by the caller
    if let Some(game) = game_of(game, unsafe { path.get() }) {
        // SAFETY: guaranteed by the caller
        unsafe { give_found(search.0.meet(&game, progress), out, set) }
    }
}

/// Leaves the server.
#[no_mangle]
pub extern "C" fn es_versus_leave_search(search: &VersusSearch) {
    search.0.leave();
}

/// Gives the last opponent that was found, if there is one.
///
/// # Safety
/// `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_opponent(
    search: &VersusSearch,
    out: *mut c_void,
    set: SetOpponent,
) {
    if let Some(opponent) = search.0.opponent() {
        // SAFETY: guaranteed by the caller
        unsafe { give_opponent(&opponent, out, set) }
    }
}

/// What the player sees of a search in the background. C++ keeps the context until `es_versus_close_wait`.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct VersusScreen {
    context: *mut c_void,
    is_away: unsafe extern "C" fn(context: *mut c_void) -> bool,
    notify: unsafe extern "C" fn(context: *mut c_void, text: Text),
    ask: unsafe extern "C" fn(context: *mut c_void),
    /// A `Reply`
    reply: unsafe extern "C" fn(context: *mut c_void) -> u8,
    /// It is too late to answer, if there is no reply yet. Gives the one before
    close: unsafe extern "C" fn(context: *mut c_void) -> u8,
}

// SAFETY: the functions can be called by any thread
unsafe impl Send for VersusScreen {}

fn reply(reply: u8) -> Reply {
    match reply {
        0 => Reply::None,
        1 => Reply::Yes,
        2 => Reply::No,
        _ => Reply::Late,
    }
}

// The functions accept the context, that C++ keeps
impl Screen for VersusScreen {
    fn is_away(&self) -> bool {
        // SAFETY: see above
        unsafe { (self.is_away)(self.context) }
    }

    fn notify(&self, text: &[u8]) {
        // SAFETY: see above
        unsafe { (self.notify)(self.context, text.into()) }
    }

    fn ask(&self) {
        // SAFETY: see above
        unsafe { (self.ask)(self.context) }
    }

    fn reply(&self) -> Reply {
        // SAFETY: see above
        reply(unsafe { (self.reply)(self.context) })
    }

    fn close(&self) -> Reply {
        // SAFETY: see above
        reply(unsafe { (self.close)(self.context) })
    }
}

/// Searches in the background, for an hour. Gives null when it cannot. To give to `es_versus_close_wait`.
///
/// # Safety
/// The functions of `screen` accept its context until then.
#[no_mangle]
pub unsafe extern "C" fn es_versus_start_wait(
    host: &'static OnlinePlayHost,
    search: &VersusSearch,
    screen: &VersusScreen,
) -> *mut Wait {
    let wait = Wait::start(host, Box::new(*screen), Arc::clone(&search.0));
    wait.map_or(std::ptr::null_mut(), |wait| Box::into_raw(Box::new(wait)))
}

/// Does it look for a player of this game?
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_waits_for(wait: &Wait, id: Text) -> bool {
    // SAFETY: guaranteed by the caller
    wait.is_for(unsafe { id.get() })
}

/// Does not wait for its end.
#[no_mangle]
pub extern "C" fn es_versus_cancel_wait(wait: &Wait) {
    wait.cancel();
}

/// Waits for its end.
///
/// # Safety
/// `wait` comes from `es_versus_start_wait` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_versus_close_wait(wait: *mut Wait) {
    if !wait.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(wait) });
    }
}

type Tell = unsafe extern "C" fn(out: *mut c_void, text: Text);

/// Who receives the text that says what a match changed.
struct Player(*mut c_void, Tell);

// SAFETY: the function can be called by any thread
unsafe impl Send for Player {}

impl Player {
    fn tell(&self, text: &[u8]) {
        // SAFETY: C++ keeps the player until `es_versus_close_news`
        unsafe { (self.1)(self.0, text.into()) }
    }
}

/// Tells the server what happens in the match that `watch` follows. Gives null when it cannot. To give to
/// `es_versus_close_news`.
///
/// # Safety
/// The ticket is valid, and `tell` accepts `out` until then.
#[no_mangle]
pub unsafe extern "C" fn es_versus_start_news(
    host: &'static OnlinePlayHost,
    ticket: Text,
    watch: &Watch,
    out: *mut c_void,
    tell: Tell,
) -> *mut Reporter {
    let player = Player(out, tell);
    let notify = Box::new(move |text: &[u8]| player.tell(text));
    // SAFETY: guaranteed by the caller
    let ticket = unsafe { ticket.get() };
    let reporter = Reporter::start(host, ticket, watch.follower(), notify);
    reporter.map_or(std::ptr::null_mut(), |reporter| {
        Box::into_raw(Box::new(reporter))
    })
}

/// The emulator is closed. The player is told later what it changed: the other one may still have something to say.
#[no_mangle]
pub extern "C" fn es_versus_leave_news(reporter: &Reporter) {
    reporter.leave();
}

/// # Safety
/// `reporter` comes from `es_versus_start_news` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_versus_close_news(reporter: *mut Reporter) {
    if !reporter.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(reporter) });
    }
}
