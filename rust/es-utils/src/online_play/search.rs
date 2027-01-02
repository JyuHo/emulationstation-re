//! A quick match, from the measure of the connection to the match that is ready to start.

use super::agreement::{self, Match};
use super::server::{self, Answer, Server};
use super::{is_flycast, not_installed, player_name, profile, say};
use super::{Game, Host, Progress, Reason};
use crate::disk::to_path;
use crate::settings_page::tr;
use crate::versus::Versus;
use crate::versus_search::{self, Opponent, Player, Relay, State};
use std::sync::{Arc, Mutex, MutexGuard, PoisonError};
use std::time::Duration;

/// The relays of `RetroArch`, by the names that the server compares: the same ones for every player
const RELAYS: [(&str, &str); 4] = [
    ("madrid", "europe-west1.relay.retroarch.com|55435"),
    ("nyc", "us-east1.relay.retroarch.com|55435"),
    ("saopaulo", "southamerica-east1.relay.retroarch.com|55435"),
    ("singapore", "asia-southeast1.relay.retroarch.com|55435"),
];

#[derive(Default)]
struct Known {
    /// What to send: the files are only read once
    request: Vec<u8>,
    /// Of this player on the server
    ticket: Option<Vec<u8>>,
    opponent: Option<Opponent>,
}

/// A page and a thread in the background can have the same one, but only one of them works with it.
pub struct Search {
    host: &'static dyn Host,
    versus: Arc<Versus>,
    game: Game,
    state: Mutex<Known>,
}

/// A match that the server gave, and the definition of the host for who joins
pub struct Found {
    pub met: Match,
    pub versus: Option<Versus>,
    pub ticket: Vec<u8>,
    pub ping: u16,
}

impl Search {
    pub fn new(host: &'static dyn Host, versus: Arc<Versus>, game: Game) -> Self {
        Search {
            host,
            versus,
            game,
            state: Mutex::default(),
        }
    }

    /// One that does not need the network
    #[cfg(test)]
    pub(super) fn measured(host: &'static dyn Host, versus: Arc<Versus>, game: Game) -> Self {
        let search = Self::new(host, versus, game);
        search.state().request = b"{}".to_vec();
        search
    }

    fn state(&self) -> MutexGuard<'_, Known> {
        self.state.lock().unwrap_or_else(PoisonError::into_inner)
    }

    pub fn versus(&self) -> &Versus {
        &self.versus
    }

    /// The last one that the server found
    pub fn opponent(&self) -> Option<Opponent> {
        self.state().opponent.clone()
    }

    /// Everything: when an opponent does not accept, looks for another one
    pub fn run(&self, progress: &dyn Progress) -> Result<Found, Reason> {
        loop {
            self.find(progress)?;
            if let Some(opponent) = self.opponent() {
                let text = say(self.host, tr("PLAYER FOUND:"));
                progress.tell(&[&text, &b" "[..], &server::label(&opponent)].concat());
            }
            if self.accept(progress)? {
                let is_there = progress.pause(Duration::from_millis(2500));
                return if is_there {
                    self.meet(&self.game, progress)
                } else {
                    Err(Reason::new())
                };
            }
        }
    }

    /// Looks for an opponent, that `opponent` gives then.
    pub fn find(&self, progress: &dyn Progress) -> Result<(), Reason> {
        if self.state().request.is_empty() {
            progress.tell(&say(self.host, tr("CHECKING YOUR CONNECTION")));
            let request = self.prepare()?;
            self.state().request = request;
        }
        progress.tell(&say(self.host, tr("LOOKING FOR A PLAYER")));
        let found = if progress.is_cancelled() {
            Err(Reason::new())
        } else {
            self.wait(progress)
        };
        if found.is_err() {
            self.leave();
        }
        found
    }

    /// How far each relay is, and what to ask to the server
    fn prepare(&self) -> Result<Vec<u8>, Reason> {
        let mut relays = RELAYS.map(|(name, place)| Relay {
            name: name.as_bytes(),
            place: place.as_bytes(),
            ping: None,
        });
        versus_search::measure(&mut relays);
        if relays.iter().all(|relay| relay.ping.is_none()) {
            let reason =
                tr("Your connection does not reach any relay, or is too slow for a match.");
            return Err(say(self.host, reason));
        }
        self.request(&relays)
            .ok_or_else(|| not_installed(self.host, &self.versus))
    }

    /// Reads both files. None when one cannot be read
    fn request(&self, relays: &[Relay]) -> Option<Vec<u8>> {
        let program = self.host.program(&self.versus);
        if program.is_empty() {
            return None;
        }
        let name = player_name(self.host);
        let profile = profile(self.host);
        let player = Player {
            name: &name,
            avatar: profile.as_ref().map_or("", |own| own.avatar).as_bytes(),
            color: profile.as_ref().map_or(0, |own| own.color),
            key: profile.and_then(|own| own.key),
        };
        // the games of Flycast have always gone through the server
        let is_new = !is_flycast(&self.versus);
        let (game, program) = (to_path(&self.game.path), to_path(&program));
        let id = &self.versus.id;
        versus_search::request(id, &player, game, program, relays, is_new).ok()
    }

    fn wait(&self, progress: &dyn Progress) -> Result<(), Reason> {
        let server = Server {
            host: self.host,
            is_cancelled: &|| progress.is_cancelled(),
        };
        let request = self.state().request.clone();
        let search = || {
            self.state().ticket = None;
            let ticket = server.search(&request)?;
            self.state().ticket = Some(ticket.clone());
            Ok::<_, Reason>(ticket)
        };
        let mut ticket = search()?;
        while !progress.is_cancelled() {
            match server.wait(&ticket)? {
                Answer::Said(State::Matched(opponent)) => {
                    self.state().opponent = Some(opponent);
                    return Ok(());
                }
                Answer::Wrong => return Err(Reason::new()),
                // the server started again
                Answer::Said(State::Unknown) => {
                    if progress.pause(Duration::from_secs(2)) {
                        ticket = search()?;
                    }
                }
                Answer::Said(_) => {}
            }
        }
        Err(Reason::new())
    }

    /// False when the opponent is gone: there can be another one
    pub fn accept(&self, progress: &dyn Progress) -> Result<bool, Reason> {
        let server = Server {
            host: self.host,
            is_cancelled: &|| progress.is_cancelled(),
        };
        let ticket = self.state().ticket.clone();
        let mut answer = Ok(Answer::Said(State::Waiting));
        while let (Some(ticket), Ok(Answer::Said(State::Waiting))) = (&ticket, &answer) {
            if progress.is_cancelled() {
                break;
            }
            answer = server.accept(ticket);
        }
        if let Ok(Answer::Said(State::Ready)) = answer {
            return Ok(true);
        }
        self.leave();
        match answer {
            Err(reason) if !reason.is_empty() => Err(reason),
            _ => Ok(false),
        }
    }

    /// The game can have changed since the start of the search: the lists may have been read again.
    pub fn meet(&self, game: &Game, progress: &dyn Progress) -> Result<Found, Reason> {
        let opponent = self.opponent().ok_or_else(Reason::new)?;
        let (code, is_host) = (&opponent.code, opponent.is_host);
        let met = agreement::meet(self.host, &self.versus, game, code, is_host, progress);
        met.map(|(met, versus)| Found {
            met,
            versus,
            ticket: self.state().ticket.clone().unwrap_or_default(),
            ping: opponent.ping,
        })
    }

    /// Leaves the server
    pub fn leave(&self) {
        let ticket = self.state().ticket.take();
        if let Some(ticket) = ticket {
            server::leave(self.host, &ticket);
        }
    }
}
