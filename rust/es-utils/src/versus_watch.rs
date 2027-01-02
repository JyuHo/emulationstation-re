//! Follows the matches of two players while `RetroArch` runs, and tells them who won.

use crate::challenge_watch::Memory;
use crate::versus::{Duel, Event, Outcome, Sample};
use crate::versus_ranking::{Progress, Stage};
use crate::versus_script::Script;
use std::io;
use std::path::Path;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex, PoisonError};
use std::thread::{self, JoinHandle};
use std::time::{Duration, Instant};

const PERIOD: Duration = Duration::from_millis(100);

/// The emulator that plays: ES reads the memory of its game, and speaks to the player
enum Game {
    RetroArch(Memory),
    Flycast(Script),
}

impl Game {
    fn sample(&mut self, duel: &Duel) -> Option<Sample> {
        match self {
            Game::RetroArch(memory) => memory.versus(duel),
            Game::Flycast(script) => script.versus(duel),
        }
    }

    fn say(&self, message: &[u8]) {
        match self {
            Game::RetroArch(memory) => memory.say(message),
            Game::Flycast(script) => script.say(message),
        }
    }
}

/// What the player is told during the game, in their language. An empty text is not shown.
#[derive(Clone, Debug, Default)]
pub struct Messages {
    pub started: Vec<u8>,
    pub won: Vec<u8>,
    pub lost: Vec<u8>,
    pub draw: Vec<u8>,
}

/// The matches of a session, for the player of this computer
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Score {
    pub won: usize,
    pub lost: usize,
    pub drawn: usize,
    /// The ones that were not played until their end
    pub abandoned: usize,
}

impl Score {
    /// `side` is the one of this computer: 0 on the left
    fn add(&mut self, outcome: Outcome, side: usize) {
        *match outcome {
            Outcome::Won(winner) if winner == side => &mut self.won,
            Outcome::Won(_) => &mut self.lost,
            Outcome::Draw => &mut self.drawn,
            Outcome::Abandoned => &mut self.abandoned,
        } += 1;
    }
}

/// The letter of a match in `Progress`
fn letter(outcome: Outcome, side: usize) -> u8 {
    match outcome {
        Outcome::Won(winner) if winner == side => b'W',
        Outcome::Won(_) => b'L',
        Outcome::Draw => b'D',
        Outcome::Abandoned => b'A',
    }
}

/// What both threads share
#[derive(Default)]
struct Shared {
    stop: AtomicBool,
    progress: Mutex<Progress>,
}

impl Shared {
    fn change(&self, change: impl FnOnce(&mut Progress)) {
        change(&mut self.progress.lock().unwrap_or_else(PoisonError::into_inner));
    }
}

pub struct Watch {
    shared: Arc<Shared>,
    thread: JoinHandle<Score>,
}

fn follow(mut game: Game, duel: &Duel, side: usize, messages: &Messages, shared: &Shared) -> Score {
    let clock = Instant::now();
    let mut referee = duel.referee();
    let mut score = Score::default();
    let mut playing = false;
    while !shared.stop.load(Ordering::Relaxed) {
        thread::sleep(PERIOD);
        let Some(sample) = game.sample(duel) else {
            continue;
        };
        match referee.sample(clock.elapsed().as_secs_f64(), sample) {
            Some(Event::Started) => {
                playing = true;
                shared.change(|progress| progress.stage = Stage::Started);
                game.say(&messages.started);
            }
            Some(Event::Over(outcome, _)) => {
                playing = false;
                score.add(outcome, side);
                shared.change(|progress| {
                    progress.results.push(letter(outcome, side));
                    progress.stage = Stage::Idle;
                });
                match outcome {
                    Outcome::Won(winner) if winner == side => game.say(&messages.won),
                    Outcome::Won(_) => game.say(&messages.lost),
                    Outcome::Draw => game.say(&messages.draw),
                    Outcome::Abandoned => {}
                }
            }
            Some(Event::Wins(_)) => shared.change(|progress| progress.stage = Stage::Rounds),
            None => {}
        }
    }
    if playing {
        score.add(Outcome::Abandoned, side);
    }
    score
}

/// Reads the progress of a `Watch`, even once it has ended
#[derive(Clone)]
pub struct Follower(Arc<Shared>);

impl Follower {
    /// What happened until now
    pub fn progress(&self) -> Progress {
        let progress = self.0.progress.lock();
        progress.unwrap_or_else(PoisonError::into_inner).clone()
    }
}

impl Watch {
    /// `RetroArch` does not have to be started yet.
    pub fn start(duel: &Duel, port: u16, side: usize, messages: Messages) -> io::Result<Self> {
        Self::follow(Game::RetroArch(Memory::open(port)?), duel, side, messages)
    }

    /// `folder` is where the script of Flycast writes. To call before it starts.
    pub fn start_script(
        duel: &Duel,
        folder: &Path,
        side: usize,
        messages: Messages,
    ) -> io::Result<Self> {
        let script = Script::open(folder, duel)?;
        Self::follow(Game::Flycast(script), duel, side, messages)
    }

    fn follow(game: Game, duel: &Duel, side: usize, messages: Messages) -> io::Result<Self> {
        let shared = Arc::new(Shared::default());
        let (duel, own) = (duel.clone(), Arc::clone(&shared));
        let thread = thread::Builder::new()
            .name("versus".into())
            .spawn(move || follow(game, &duel, side, &messages, &own))?;
        Ok(Watch { shared, thread })
    }

    pub fn follower(&self) -> Follower {
        Follower(Arc::clone(&self.shared))
    }

    /// What happened until now
    pub fn progress(&self) -> Progress {
        self.follower().progress()
    }

    /// To call once the emulator is closed
    pub fn finish(self) -> Score {
        self.shared.stop.store(true, Ordering::Relaxed);
        self.thread.join().unwrap_or_default()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::versus::tests::DEFINITION;
    use crate::versus::Versus;
    use std::net::{Ipv4Addr, UdpSocket};
    use std::sync::Mutex;

    /// A `RetroArch` where the player on the left wins with 3, then leaves the second match
    #[test]
    fn a_session() {
        let game = UdpSocket::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
        game.set_read_timeout(Some(Duration::from_millis(50)))
            .unwrap();
        let port = game.local_addr().unwrap().port();
        let (left, said) = (Arc::new(Mutex::new(0)), Arc::new(Mutex::new(Vec::new())));
        let stop = Arc::new(AtomicBool::new(false));
        let thread = {
            let (left, said, stop) = (Arc::clone(&left), Arc::clone(&said), Arc::clone(&stop));
            thread::spawn(move || {
                let mut question = [0; 256];
                while !stop.load(Ordering::Relaxed) {
                    let Ok((length, from)) = game.recv_from(&mut question) else {
                        continue;
                    };
                    let question = String::from_utf8_lossy(&question[..length]).into_owned();
                    let value = match question.split(' ').nth(1) {
                        _ if question.starts_with("SHOW_MSG") => {
                            said.lock().unwrap().push(question);
                            continue;
                        }
                        Some("a868") => *left.lock().unwrap(),
                        Some("a869") => 0,
                        _ => 1,
                    };
                    let place = question.trim_end_matches(" 1");
                    let _ = game.send_to(format!("{place} {value:02x}\n").as_bytes(), from);
                }
            })
        };
        let versus = Versus::read(DEFINITION.as_bytes()).unwrap();
        let text = |text: &str| text.as_bytes().to_vec();
        let messages = Messages {
            started: text("go"),
            won: text("won"),
            lost: text("lost"),
            draw: text("draw"),
        };
        let watch = Watch::start(&versus.duel.unwrap(), port, 1, messages).unwrap();
        for wins in [0, 3, 0] {
            *left.lock().unwrap() = wins;
            thread::sleep(Duration::from_millis(1100));
        }
        let progress = watch.progress();
        assert_eq!(
            (&progress.results[..], progress.stage),
            (&b"L"[..], Stage::Started)
        );
        let score = watch.finish();
        stop.store(true, Ordering::Relaxed);
        thread.join().unwrap();
        assert_eq!(
            score,
            Score {
                won: 0,
                lost: 1,
                drawn: 0,
                abandoned: 1
            }
        );
        assert_eq!(
            *said.lock().unwrap(),
            ["SHOW_MSG go", "SHOW_MSG lost", "SHOW_MSG go"]
        );
    }
}
