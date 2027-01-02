//! The questions to the matchmaking server: it puts two players together. Each function waits for the answer, so none is
//! for the thread of the interface.

use super::{Host, Reason};
use crate::host::{Level, Request, Sent};
use crate::http::{IN_PROGRESS, SUCCESS};
use crate::online::Key;
use crate::settings_page::Label;
use crate::versus_app::{explain_socket, explain_status, server_page, server_socket};
use crate::versus_search::{self, Opponent, State};
use std::thread;
use std::time::{Duration, Instant};

/// The server waits up to twenty seconds before it answers
const PATIENCE: Duration = Duration::from_secs(40);

fn address(host: &dyn Host) -> Vec<u8> {
    server_page(&host.setting("global.versus.server"))
}

/// The same for a `WebSocket`
pub(super) fn socket_address(host: &dyn Host) -> Vec<u8> {
    server_socket(&address(host))
}

fn say(host: &dyn Host, label: Label) -> Reason {
    super::say(host, label)
}

/// Why the server did not open a `WebSocket`
pub(super) fn explain(host: &dyn Host, status: i64) -> Reason {
    say(host, explain_status(status))
}

/// Why the server closed a `WebSocket`
pub(super) fn explain_end(host: &dyn Host, reason: &[u8]) -> Reason {
    say(host, explain_socket(reason))
}

/// Asks a page, or gives it `body`. Does not wait.
pub(super) fn send<'a>(host: &'a dyn Host, page: &str, body: &[u8]) -> Box<dyn Sent + 'a> {
    let headers = if body.is_empty() {
        Vec::new()
    } else {
        vec![b"Content-Type: application/json".to_vec()]
    };
    host.send(&Request {
        address: &[&address(host), page.as_bytes()].concat(),
        file: b"",
        headers,
        content: body,
        is_verified: true,
        is_compressed: false,
        is_quiet: false,
    })
}

/// Gives the answer of a page. The reason is empty when the player gave up.
pub fn ask(
    host: &dyn Host,
    page: &str,
    body: &[u8],
    is_cancelled: &dyn Fn() -> bool,
) -> Result<Vec<u8>, Reason> {
    let request = send(host, page, body);
    let end = Instant::now() + PATIENCE;
    while request.status() == IN_PROGRESS && Instant::now() < end && !is_cancelled() {
        thread::sleep(Duration::from_millis(20));
    }
    let status = request.status();
    if status == SUCCESS {
        return Ok(request.content());
    }
    if is_cancelled() {
        return Err(Reason::new());
    }
    let line = format!("Versus: {page}: {status} ");
    host.log(
        Level::Warning,
        &[line.as_bytes(), &request.error()].concat(),
    );
    // a status of its own, or nothing that the player can understand
    let known = if matches!(status, 403 | 429) {
        status
    } else {
        0
    };
    Err(explain(host, known.into()))
}

/// What a player who waits for somebody hears
#[derive(Debug, PartialEq, Eq)]
pub enum Answer {
    Said(State),
    /// Not an answer of this server
    Wrong,
}

/// The questions of one search
pub struct Server<'a> {
    pub host: &'a dyn Host,
    pub is_cancelled: &'a dyn Fn() -> bool,
}

fn ticket_body(ticket: &[u8]) -> Vec<u8> {
    [br#"{"ticket":""#, ticket, br#""}"#].concat()
}

impl Server<'_> {
    /// Gives the ticket of this player
    pub fn search(&self, request: &[u8]) -> Result<Vec<u8>, Reason> {
        let answer = ask(self.host, "/v1/search", request, self.is_cancelled)?;
        versus_search::ticket(&answer).ok_or_else(|| explain(self.host, 0))
    }

    fn ask_state(&self, page: &str, ticket: &[u8]) -> Result<Answer, Reason> {
        let answer = ask(self.host, page, &ticket_body(ticket), self.is_cancelled)?;
        Ok(versus_search::state(&answer).map_or(Answer::Wrong, Answer::Said))
    }

    /// Up to half a minute: the server answers when it has something to say
    pub fn wait(&self, ticket: &[u8]) -> Result<Answer, Reason> {
        self.ask_state("/v1/wait", ticket)
    }

    /// This player wants the match that was found. Waits as well, until the opponent has answered.
    pub fn accept(&self, ticket: &[u8]) -> Result<Answer, Reason> {
        self.ask_state("/v1/accept", ticket)
    }
}

/// This player does not wait any more. The server finds it out by itself if it does not hear it
pub fn leave(host: &dyn Host, ticket: &[u8]) {
    let end = Instant::now() + Duration::from_secs(3);
    let _ = ask(host, "/v1/leave", &ticket_body(ticket), &|| {
        Instant::now() > end
    });
}

/// Removes the player who has this key. The server refuses what is not one
pub fn forget(host: &dyn Host, key: &[u8]) -> Result<(), Reason> {
    let body = Key::read(key).map(|key| versus_search::forget(&key));
    ask(host, "/v1/forget", &body.unwrap_or_default(), &|| false).map(drop)
}

/// Puts the player on another key, with their ranking. Asking again does nothing more
pub fn replace(host: &dyn Host, old: &[u8], new: &[u8]) -> Result<(), Reason> {
    let keys = Key::read(old).zip(Key::read(new));
    let body = keys.map(|(old, new)| versus_search::replace(&old, &new));
    ask(host, "/v1/replace", &body.unwrap_or_default(), &|| false).map(drop)
}

/// `Éloïse (42 ms)`
pub fn label(opponent: &Opponent) -> Vec<u8> {
    let ping = format!(" ({} ms)", opponent.ping);
    [&opponent.name, ping.as_bytes()].concat()
}
