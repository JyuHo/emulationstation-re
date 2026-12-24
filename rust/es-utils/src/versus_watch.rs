//! Follows the matches of two players while `RetroArch` runs, and tells them who won.

use crate::challenge_watch::Memory;
use crate::versus::{Duel, Event, Outcome, Referee};
use std::io;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::thread::{self, JoinHandle};
use std::time::{Duration, Instant};

const PERIOD: Duration = Duration::from_millis(100);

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

pub struct Watch {
    stop: Arc<AtomicBool>,
    thread: JoinHandle<Score>,
}

fn follow(
    mut memory: Memory,
    duel: &Duel,
    side: usize,
    messages: &Messages,
    stop: &AtomicBool,
) -> Score {
    let clock = Instant::now();
    let mut referee = Referee::new(duel.target);
    let mut score = Score::default();
    let mut playing = false;
    while !stop.load(Ordering::Relaxed) {
        thread::sleep(PERIOD);
        let Some(sample) = memory.versus(duel) else {
            continue;
        };
        match referee.sample(clock.elapsed().as_secs_f64(), sample) {
            Some(Event::Started) => {
                playing = true;
                memory.say(&messages.started);
            }
            Some(Event::Over(outcome, _)) => {
                playing = false;
                score.add(outcome, side);
                match outcome {
                    Outcome::Won(winner) if winner == side => memory.say(&messages.won),
                    Outcome::Won(_) => memory.say(&messages.lost),
                    Outcome::Draw => memory.say(&messages.draw),
                    Outcome::Abandoned => {}
                }
            }
            Some(Event::Wins(_)) | None => {}
        }
    }
    if playing {
        score.add(Outcome::Abandoned, side);
    }
    score
}

impl Watch {
    /// `RetroArch` does not have to be started yet.
    pub fn start(duel: &Duel, port: u16, side: usize, messages: Messages) -> io::Result<Self> {
        let memory = Memory::open(port)?;
        let stop = Arc::new(AtomicBool::new(false));
        let (duel, stopped) = (duel.clone(), Arc::clone(&stop));
        let thread = thread::Builder::new()
            .name("versus".into())
            .spawn(move || follow(memory, &duel, side, &messages, &stopped))?;
        Ok(Watch { stop, thread })
    }

    /// To call once the emulator is closed
    pub fn finish(self) -> Score {
        self.stop.store(true, Ordering::Relaxed);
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
