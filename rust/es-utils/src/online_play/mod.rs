//! The matches on the internet: what ES asks to the matchmaking server, the connection through which both players meet,
//! and the searches, with the page that shows them or in the background.

use crate::host::{Level, Request, Sent};
use crate::online::{self, Key};
use crate::online_pages::{avatar_find, avatar_name, profile_color};
use crate::os::RawFd;
use crate::settings_page::Label;
use crate::versus::{Emulator, Versus};
use crate::versus_app::{self, Piece};
use crate::versus_room::Prints;
use std::path::PathBuf;
use std::sync::atomic::AtomicBool;
use std::thread;
use std::time::{Duration, Instant};

pub mod agreement;
pub mod challenges;
pub mod news;
pub mod rankings;
pub mod search;
pub mod server;
pub mod tunnel;
pub mod wait;

#[cfg(test)]
mod ranking_tests;
#[cfg(test)]
mod tests;

/// Why something did not work, for the player. Empty when there is nothing to say: they gave up, for example.
pub type Reason = Vec<u8>;

/// A game of the player: C++ knows which one it is by its number.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Game {
    pub id: usize,
    pub path: Vec<u8>,
}

/// What is wrong with the files of the player
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Files {
    pub are_right: bool,
    pub are_different: bool,
    /// What to do then
    pub advice: Vec<u8>,
}

/// What comes from a `WebSocket`
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Message {
    /// Not yet
    Nothing,
    Text(Vec<u8>),
    Packets(Vec<u8>),
    Closed(Vec<u8>),
}

/// A connection to the server, for one thread
pub trait Socket {
    /// False when the connection is lost
    fn send(&mut self, message: &[u8]) -> bool;
    /// The server forgets a connection where nothing happens
    fn keep_alive(&mut self);
    fn receive(&mut self) -> Message;
    /// Until there is something to read, here or in `other`
    fn wait(&self, other: Option<RawFd>, time: Duration);
}

/// What the matches need from the rest of ES. Any thread can call it.
pub trait Host: Sync {
    fn log(&self, level: Level, text: &[u8]);
    fn translate(&self, text: &str) -> Vec<u8>;
    fn setting(&self, name: &str) -> Vec<u8>;
    fn change_setting(&self, name: &str, value: &[u8]);
    fn send<'a>(&'a self, request: &Request) -> Box<dyn Sent + 'a>;
    /// Opens a `WebSocket`, until `stops`. The error is the status of the server and why, for the log
    fn connect(
        &self,
        address: &[u8],
        token: &[u8],
        stops: &AtomicBool,
    ) -> Result<Box<dyn Socket>, (i64, Vec<u8>)>;

    /// The core or the emulator of a game, or nothing when it is not installed
    fn program(&self, versus: &Versus) -> Vec<u8>;
    /// Where the definitions of the games are
    fn definitions(&self) -> PathBuf;
    fn find_game(&self, versus: &Versus) -> Option<Game>;
    fn files(&self, versus: &Versus, game: Option<&Game>) -> Files;
}

/// What the work and the page that shows it say to each other
pub trait Progress {
    /// The player gave up
    fn is_cancelled(&self) -> bool;
    /// Shows what happens
    fn tell(&self, text: &[u8]);

    /// False when the player gave up
    fn pause(&self, time: Duration) -> bool {
        let end = Instant::now() + time;
        while Instant::now() < end && !self.is_cancelled() {
            thread::sleep(Duration::from_millis(20));
        }
        !self.is_cancelled()
    }
}

fn say(host: &dyn Host, label: Label) -> Vec<u8> {
    host.translate(label.text)
}

fn say_all(host: &dyn Host, pieces: &[Piece]) -> Vec<u8> {
    let say = |piece: &Piece| match std::str::from_utf8(&piece.text) {
        Ok(text) if piece.translated => host.translate(text),
        _ => piece.text.clone(),
    };
    pieces.iter().flat_map(say).collect()
}

fn is_flycast(versus: &Versus) -> bool {
    versus.emulator == Emulator::Flycast
}

fn not_installed(host: &dyn Host, versus: &Versus) -> Reason {
    let pieces = versus_app::not_installed(is_flycast(versus), &versus.core);
    say_all(host, &pieces)
}

/// Reads both files. None when the program is not installed, or when one cannot be read
fn read_prints(host: &dyn Host, versus: &Versus, game: &Game) -> Option<Prints> {
    let program = host.program(versus);
    let (game, program) = (
        crate::disk::to_path(&game.path),
        crate::disk::to_path(&program),
    );
    if program.as_os_str().is_empty() {
        return None;
    }
    Prints::of_files(game, program).ok()
}

/// Who the player is for the others, if they have chosen a name
struct Profile {
    name: Vec<u8>,
    key: Option<Key>,
    avatar: &'static str,
    color: u8,
}

const KEY: &str = "global.online.key";

/// The secret key of this computer, made the first time: otherwise the friend code would change
fn own_key(host: &dyn Host) -> Option<Key> {
    Key::read(&host.setting(KEY)).or_else(|| {
        let key = Key::random().ok()?;
        host.change_setting(KEY, &key.text());
        Some(key)
    })
}

fn profile(host: &dyn Host) -> Option<Profile> {
    let name = online::name(&host.setting("global.online.name"))?;
    let color = crate::numbers::to_integer(&host.setting("global.online.color"));
    Some(Profile {
        name: name.into_bytes(),
        key: own_key(host),
        avatar: avatar_name(avatar_find(&host.setting("global.online.avatar"))),
        color: u8::try_from(profile_color(color)).unwrap_or(0),
    })
}

/// As the other players see it
fn player_name(host: &dyn Host) -> Vec<u8> {
    profile(host).map_or_else(
        || crate::text::trim(&host.setting("global.netplay.nickname")).to_vec(),
        |profile| profile.name,
    )
}
