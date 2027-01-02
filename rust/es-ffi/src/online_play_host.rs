//! What the matches on the internet need from the rest of ES.

use crate::http::{Log, Logged, Options};
use crate::text::{append_to_vec, Append, Text};
use crate::versus_socket::{VersusSocket, Wait};
use es_utils::host::{Level, Request, Sent};
use es_utils::online_play::{Files, Game, Host, Progress, Socket};
use es_utils::os::OsStringExt;
use es_utils::versus::Versus;
use std::ffi::{c_void, OsString};
use std::path::PathBuf;
use std::sync::atomic::AtomicBool;

/// The name of ES for the server
pub(crate) const AGENT: &[u8] = b"EmulationStation-RE";

/// What is wrong with the files of the player
#[repr(C)]
pub struct VersusFilesState {
    is_right: bool,
    is_different: bool,
}

/// The rest of ES, for the matches. The functions can be called by any thread.
#[repr(C)]
pub struct OnlinePlayHost {
    log: Log,
    translate: unsafe extern "C" fn(text: Text, out: *mut c_void, Append),
    setting: unsafe extern "C" fn(name: Text, out: *mut c_void, Append),
    change_setting: unsafe extern "C" fn(name: Text, value: Text),
    uses_file_cache: unsafe extern "C" fn() -> bool,
    wait: Wait,
    definitions: unsafe extern "C" fn(out: *mut c_void, Append),
    program: unsafe extern "C" fn(&Versus, out: *mut c_void, Append),
    /// Gives null without the game, or `append` receives its path
    find_game: unsafe extern "C" fn(&Versus, out: *mut c_void, Append) -> *mut c_void,
    /// `append` receives what to do when they are wrong. The game can be null
    files: unsafe extern "C" fn(
        &Versus,
        game: *mut c_void,
        out: *mut c_void,
        Append,
    ) -> VersusFilesState,
}

/// What a function of C++ gives.
fn given_by<T>(give: impl FnOnce(*mut c_void, Append) -> T) -> (Vec<u8>, T) {
    let mut text = Vec::new();
    let result = give((&raw mut text).cast(), append_to_vec);
    (text, result)
}

/// A game of C++, that only it uses.
pub(crate) fn game_pointer(game: Option<&Game>) -> *mut c_void {
    game.map_or(std::ptr::null_mut(), |game| game.id as *mut c_void)
}

/// None when it is null.
pub(crate) fn game_of(pointer: *mut c_void, path: &[u8]) -> Option<Game> {
    (!pointer.is_null()).then(|| Game {
        id: pointer as usize,
        path: path.to_vec(),
    })
}

// The texts are valid for the time of each call and C++ copies them. What it gives goes to `append_to_vec`, which accepts it.
impl Host for OnlinePlayHost {
    fn log(&self, level: Level, text: &[u8]) {
        // SAFETY: see above
        unsafe { (self.log)(level, text.into()) }
    }

    fn translate(&self, text: &str) -> Vec<u8> {
        // SAFETY: see above
        given_by(|out, append| unsafe { (self.translate)(text.as_bytes().into(), out, append) }).0
    }

    fn setting(&self, name: &str) -> Vec<u8> {
        // SAFETY: see above
        given_by(|out, append| unsafe { (self.setting)(name.as_bytes().into(), out, append) }).0
    }

    fn change_setting(&self, name: &str, value: &[u8]) {
        // SAFETY: see above
        unsafe { (self.change_setting)(name.as_bytes().into(), value.into()) }
    }

    fn send<'a>(&'a self, request: &Request) -> Box<dyn Sent + 'a> {
        let options = Options {
            file: request.file,
            headers: request.headers.iter().map(Vec::as_slice).collect(),
            content: request.content,
            agent: AGENT,
            cookies: b"",
            connect_timeout: 5_000,
            is_verified: request.is_verified,
            is_compressed: request.is_compressed,
            is_quiet: request.is_quiet,
            // SAFETY: it has no argument
            use_cache: unsafe { (self.uses_file_cache)() },
        };
        Box::new(Logged::open(request.address, &options, self.log))
    }

    fn connect(
        &self,
        address: &[u8],
        token: &[u8],
        stops: &AtomicBool,
    ) -> Result<Box<dyn Socket>, (i64, Vec<u8>)> {
        let socket = VersusSocket::open(address, token, stops, self.wait)?;
        Ok(Box::new(socket))
    }

    fn program(&self, versus: &Versus) -> Vec<u8> {
        // SAFETY: see above
        given_by(|out, append| unsafe { (self.program)(versus, out, append) }).0
    }

    fn definitions(&self) -> PathBuf {
        // SAFETY: see above
        let (folder, ()) = given_by(|out, append| unsafe { (self.definitions)(out, append) });
        PathBuf::from(OsString::from_vec(folder))
    }

    fn find_game(&self, versus: &Versus) -> Option<Game> {
        let (path, game) = given_by(|out, append| {
            // SAFETY: see above
            unsafe { (self.find_game)(versus, out, append) }
        });
        game_of(game, &path)
    }

    fn files(&self, versus: &Versus, game: Option<&Game>) -> Files {
        let game = game_pointer(game);
        let (advice, state) = given_by(|out, append| {
            // SAFETY: see above, and the game comes from C++
            unsafe { (self.files)(versus, game, out, append) }
        });
        Files {
            are_right: state.is_right,
            are_different: state.is_different,
            advice,
        }
    }
}

/// What a page and the work that it shows say to each other.
#[repr(C)]
pub struct VersusProgress {
    context: *mut c_void,
    is_cancelled: unsafe extern "C" fn(context: *mut c_void) -> bool,
    tell: unsafe extern "C" fn(context: *mut c_void, text: Text),
}

// C++ gives functions that accept the context, for the time of the work
impl Progress for VersusProgress {
    fn is_cancelled(&self) -> bool {
        // SAFETY: see above
        unsafe { (self.is_cancelled)(self.context) }
    }

    fn tell(&self, text: &[u8]) {
        // SAFETY: see above
        unsafe { (self.tell)(self.context, text.into()) }
    }
}
