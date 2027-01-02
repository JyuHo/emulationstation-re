//! What a page shows of the other players: how many wait for each game, and the best ones of a game. Nothing waits for the
//! server here: the page asks again at each of its turns.

use super::{profile, server, Host};
use crate::host::Sent;
use crate::http::{IN_PROGRESS, SUCCESS};
use crate::versus_ranking::{self, Ranking};
use crate::versus_search;

/// Nothing while the server thinks; then its answer, that is empty when something is wrong.
fn answer(request: &mut Option<Box<dyn Sent>>) -> Option<Vec<u8>> {
    let status = request.as_ref()?.status();
    if status == IN_PROGRESS {
        return None;
    }
    let ended = request.take()?;
    Some(if status == SUCCESS {
        ended.content()
    } else {
        Vec::new()
    })
}

/// How many players wait for each game.
pub struct Players {
    host: &'static dyn Host,
    request: Option<Box<dyn Sent>>,
    answer: Vec<u8>,
    /// Before asking again, in milliseconds
    wait: i32,
}

impl Players {
    pub fn new(host: &'static dyn Host) -> Self {
        Players {
            host,
            request: None,
            answer: Vec::new(),
            wait: 0,
        }
    }

    /// True when there is a new answer. `time` is in milliseconds.
    pub fn update(&mut self, time: i32) -> bool {
        const PAUSE: i32 = 15_000;
        self.wait = self.wait.saturating_sub(time);
        if self.request.is_none() {
            if self.wait <= 0 {
                self.request = Some(server::send(self.host, "/v1/players", b""));
            }
            return false;
        }
        let Some(answer) = answer(&mut self.request) else {
            return false;
        };
        self.answer = answer;
        self.wait = PAUSE;
        true
    }

    /// 0 when nobody knows
    pub fn waiting(&self, game: &[u8]) -> u32 {
        versus_search::waiting(&self.answer, game).unwrap_or(0)
    }
}

#[derive(Debug, PartialEq, Eq)]
pub enum Best {
    Asking,
    Ready(Ranking),
    Failed,
}

/// The best players of a game, and the place of this one.
pub struct BestPlayers {
    request: Option<Box<dyn Sent>>,
    best: Best,
}

impl BestPlayers {
    pub fn ask(host: &'static dyn Host, game: &[u8]) -> Self {
        let key = profile(host).and_then(|profile| profile.key);
        let question = versus_ranking::question(game, key.as_ref());
        BestPlayers {
            request: Some(server::send(host, "/v1/ranking", &question)),
            best: Best::Asking,
        }
    }

    pub fn update(&mut self) -> &Best {
        if let Some(answer) = answer(&mut self.request) {
            self.best = versus_ranking::ranking(&answer).map_or(Best::Failed, Best::Ready);
        }
        &self.best
    }
}
