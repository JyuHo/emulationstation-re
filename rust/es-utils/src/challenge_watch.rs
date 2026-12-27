//! Follows a challenge while its game runs: asks `RetroArch` for the memory of the game, on this computer only.

use crate::challenge::{Challenge, Rules};
use crate::challenge_memory::{Cell, Condition};
use crate::challenge_run::{Event, Referee, Refusal, Run, Sample};
use crate::versus::{self, Duel};
use std::io;
use std::net::{Ipv4Addr, UdpSocket};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::thread::{self, JoinHandle};
use std::time::{Duration, Instant};

const PERIOD: Duration = Duration::from_millis(100);
/// `RetroArch` answers between two frames
const PATIENCE: Duration = Duration::from_millis(250);
/// Between two messages about the rank
const QUIET: f64 = 3.0;

/// What the player is told during the game, in their language. An empty text is not shown.
#[derive(Clone, Debug, Default)]
pub struct Messages {
    pub started: Vec<u8>,
    pub continued: Vec<u8>,
    /// For a requirement without a message
    pub settings: Vec<u8>,
    /// Before the number of the rank
    pub rank: Vec<u8>,
}

#[derive(Debug, Default, PartialEq)]
pub struct Outcome {
    pub runs: Vec<Run>,
    /// False when the memory could never be read: the core does not give it, or the address is wrong
    pub readable: bool,
}

pub struct Watch {
    stop: Arc<AtomicBool>,
    thread: JoinHandle<Outcome>,
}

/// A port that nothing uses now. `RetroArch` cannot choose one by itself and tell it.
pub fn free_port() -> io::Result<u16> {
    let socket = UdpSocket::bind((Ipv4Addr::UNSPECIFIED, 0))?;
    Ok(socket.local_addr()?.port())
}

/// The bytes of `READ_CORE_MEMORY c0a0 01 02`, if it is the answer about this address
fn bytes_of(answer: &[u8], cell: &Cell) -> Option<Vec<u8>> {
    let mut words = std::str::from_utf8(answer).ok()?.split_ascii_whitespace();
    if words.next() != Some(cell.space.command()) {
        return None;
    }
    let address = u32::from_str_radix(words.next()?, 16).ok()?;
    let byte = |word| u8::from_str_radix(word, 16).ok();
    let bytes: Option<Vec<u8>> = words.map(byte).collect(); // `-1` and why, when it cannot be read
    bytes.filter(|bytes| (address, bytes.len()) == cell.span())
}

/// The memory of the game that a `RetroArch` of this computer runs
pub struct Memory {
    socket: UdpSocket,
    readable: bool,
}

impl Memory {
    pub fn open(port: u16) -> io::Result<Self> {
        let socket = UdpSocket::bind((Ipv4Addr::LOCALHOST, 0))?;
        socket.connect((Ipv4Addr::LOCALHOST, port))?;
        socket.set_read_timeout(Some(PATIENCE))?;
        Ok(Memory {
            socket,
            readable: false,
        })
    }

    fn read(&mut self, cell: &Cell) -> Option<i64> {
        let (address, length) = cell.span();
        let question = format!("{} {address:x} {length}", cell.space.command());
        self.socket.send(question.as_bytes()).ok()?;
        let end = Instant::now() + PATIENCE;
        let mut answer = [0; 512];
        // an answer that came too late may be there before the right one
        while Instant::now() < end {
            let length = match self.socket.recv(&mut answer) {
                // a program that ES started has just ended
                Err(error) if error.kind() == io::ErrorKind::Interrupted => continue,
                received => received.ok()?,
            };
            if let Some(bytes) = bytes_of(&answer[..length], cell) {
                self.readable = true;
                return cell.decode(&bytes);
            }
            if answer.starts_with(cell.space.command().as_bytes())
                && answer[..length].windows(3).any(|word| word == b" -1")
            {
                return None;
            }
        }
        None
    }

    fn holds(&mut self, condition: &Condition) -> Option<bool> {
        self.read(&condition.cell)
            .map(|number| condition.holds(number))
    }

    /// Nothing when it is not known whether someone plays
    fn sample(&mut self, rules: &Rules) -> Option<Sample> {
        for playing in &rules.playing {
            if !self.holds(playing)? {
                return Some(Sample {
                    score: self.read(&rules.score),
                    ..Sample::default()
                });
            }
        }
        let mut is = |condition: &Option<Condition>| {
            condition
                .as_ref()
                .is_some_and(|condition| self.holds(condition) == Some(true))
        };
        let (finished, continued) = (is(&rules.finished), is(&rules.continued));
        let mut requires = rules.requires.iter();
        Some(Sample {
            playing: true,
            finished,
            continued,
            missing: requires
                .position(|requirement| self.holds(&requirement.condition) == Some(false)),
            score: self.read(&rules.score),
        })
    }

    /// Nothing when a part cannot be read
    pub fn versus(&mut self, duel: &Duel) -> Option<versus::Sample> {
        let [left, right] = &duel.humans;
        let mut starts = true;
        for condition in &duel.starts {
            starts &= self.holds(condition)?;
        }
        Some(versus::Sample {
            humans: self.holds(left)?
                && self.holds(right)?
                && match &duel.playing {
                    Some(playing) => self.holds(playing)?,
                    None => true,
                },
            starts,
            wins: [
                duel.wins[0].of(self.read(&duel.wins[0].cell)?),
                duel.wins[1].of(self.read(&duel.wins[1].cell)?),
            ],
        })
    }

    /// Shows a message over the game
    pub fn say(&self, message: &[u8]) {
        let line: Vec<u8> = message
            .iter()
            .copied()
            .filter(|byte| *byte >= b' ')
            .collect();
        if !line.is_empty() {
            let _ = self.socket.send(&[b"SHOW_MSG ", &line[..]].concat());
        }
    }
}

/// Tells the player which places of the ranking they take
struct Ranking {
    /// The scores to beat, best first
    scores: Vec<i64>,
    told: usize,
    quiet_until: f64,
}

impl Ranking {
    fn new(mut scores: Vec<i64>) -> Self {
        scores.sort_unstable_by(|a, b| b.cmp(a));
        let told = scores.len() + 1;
        Ranking {
            scores,
            told,
            quiet_until: 0.0,
        }
    }

    fn start(&mut self) {
        self.told = self.scores.len() + 1;
    }

    /// The rank of this score, if it is better than the last one that was told
    fn reach(&mut self, now: f64, score: i64) -> Option<usize> {
        let rank = self.scores.partition_point(|&other| other >= score) + 1;
        if rank >= self.told || now < self.quiet_until {
            return None;
        }
        self.told = rank;
        self.quiet_until = now + QUIET;
        Some(rank)
    }
}

fn follow(
    mut memory: Memory,
    rules: &Rules,
    scores: Vec<i64>,
    messages: &Messages,
    stop: &AtomicBool,
) -> Outcome {
    let clock = Instant::now();
    let mut referee = Referee::new(rules.gap, rules.goal);
    let worth = |score| rules.goal.worth(score);
    let mut ranking = Ranking::new(scores.into_iter().map(worth).collect());
    while !stop.load(Ordering::Relaxed) {
        thread::sleep(PERIOD);
        let Some(sample) = memory.sample(rules) else {
            continue;
        };
        let now = clock.elapsed().as_secs_f64();
        match referee.sample(now, sample) {
            Some(Event::Started) => {
                ranking.start();
                memory.say(&messages.started);
            }
            Some(Event::Refused(Refusal::Continue)) => memory.say(&messages.continued),
            Some(Event::Refused(Refusal::Settings(index))) => {
                let message = &rules.requires[index].message;
                let has_one = !message.is_empty();
                memory.say(if has_one { message } else { &messages.settings });
            }
            Some(Event::Score(score)) => {
                if let Some(rank) = ranking
                    .reach(now, worth(score))
                    .filter(|_| !messages.rank.is_empty())
                {
                    memory.say(&[&messages.rank[..], format!(" {rank}").as_bytes()].concat());
                }
            }
            None => {}
        }
    }
    Outcome {
        runs: referee.finish(clock.elapsed().as_secs_f64()),
        readable: memory.readable,
    }
}

impl Watch {
    /// `scores` are the ones of the ranking. `RetroArch` does not have to be started yet.
    pub fn start(
        challenge: &Challenge,
        port: u16,
        scores: Vec<i64>,
        messages: Messages,
    ) -> io::Result<Self> {
        let memory = Memory::open(port)?;
        let stop = Arc::new(AtomicBool::new(false));
        let (rules, stopped) = (challenge.rules.clone(), Arc::clone(&stop));
        let thread = thread::Builder::new()
            .name("challenge".into())
            .spawn(move || follow(memory, &rules, scores, &messages, &stopped))?;
        Ok(Watch { stop, thread })
    }

    /// To call once the emulator is closed
    pub fn finish(self) -> Outcome {
        self.stop.store(true, Ordering::Relaxed);
        self.thread.join().unwrap_or_default()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::challenge::{read, tests::DEFINITION};
    use crate::challenge_memory::Space;

    #[test]
    fn answers() {
        let rules = read(DEFINITION.as_bytes()).remove(0).unwrap().rules;
        let bytes = |answer: &str| bytes_of(answer.as_bytes(), &rules.score);
        assert_eq!(
            bytes("READ_CORE_MEMORY c0a0 01 02 FF\n"),
            Some(vec![1, 2, 255])
        );
        for wrong in [
            "READ_CORE_MEMORY c0a0 -1 no descriptor for address\n",
            "READ_CORE_MEMORY c0a5 01 02 03\n",
            "READ_CORE_MEMORY c0a0 01 02\n",
            "READ_CORE_MEMORY",
            "",
        ] {
            assert_eq!(bytes(wrong), None, "{wrong}");
        }
        // the main memory has its own command
        let mut cell = rules.score.clone();
        cell.space = Space::Ram;
        assert_eq!(
            bytes_of(b"READ_CORE_RAM c0a0 01 02 FF\n", &cell),
            Some(vec![1, 2, 255])
        );
        assert_eq!(bytes_of(b"READ_CORE_MEMORY c0a0 01 02 FF\n", &cell), None);
    }

    #[test]
    fn ranks() {
        let mut ranking = Ranking::new(vec![100, 300, 200]);
        assert_eq!(ranking.reach(0.0, 100), None); // the first one who had a score keeps the place
        assert_eq!(ranking.reach(1.0, 110), Some(3));
        assert_eq!(ranking.reach(2.0, 210), None); // too soon
        assert_eq!(ranking.reach(5.0, 210), Some(2));
        assert_eq!(ranking.reach(9.0, 220), None);
        assert_eq!(ranking.reach(9.0, 301), Some(1));
        ranking.start();
        assert_eq!(ranking.reach(20.0, 110), Some(3));
    }

    /// A game that plays by itself: its score is 10 more at each reading.
    #[test]
    fn a_whole_game() {
        let game = UdpSocket::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
        game.set_read_timeout(Some(Duration::from_secs(5))).unwrap();
        let challenge = read(DEFINITION.as_bytes()).remove(0).unwrap();
        let messages = Messages {
            started: b"Go".to_vec(),
            rank: b"Rank".to_vec(),
            ..Messages::default()
        };
        let watch = Watch::start(
            &challenge,
            game.local_addr().unwrap().port(),
            vec![50],
            messages,
        )
        .unwrap();

        let (mut score, mut said) = (0u8, Vec::new());
        let mut question = [0; 512];
        while score < 40 {
            let (length, from) = match game.recv_from(&mut question) {
                Err(error) if error.kind() == io::ErrorKind::Interrupted => continue,
                received => received.unwrap(),
            };
            let question = std::str::from_utf8(&question[..length]).unwrap();
            let answer = match question.split(' ').nth(1) {
                Some("c0a5") => "READ_CORE_MEMORY c0a5 01\n".into(),
                Some("c0a6") => "READ_CORE_MEMORY c0a6 00\n".into(),
                Some("c0a0") => {
                    score += 1;
                    format!("READ_CORE_MEMORY c0a0 {}0 0{} 00\n", score % 10, score / 10)
                }
                _ => {
                    said.push(question.to_owned());
                    continue;
                }
            };
            game.send_to(answer.as_bytes(), from).unwrap();
        }
        let outcome = watch.finish();
        assert_eq!(said, ["SHOW_MSG Go", "SHOW_MSG Rank 1"]);
        assert!(outcome.readable);
        assert_eq!(outcome.runs.len(), 1);
        assert_eq!(
            (outcome.runs[0].score, outcome.runs[0].refused),
            (400, None)
        );
    }

    #[test]
    fn nobody_answers() {
        let challenge = read(DEFINITION.as_bytes()).remove(0).unwrap();
        let watch = Watch::start(
            &challenge,
            free_port().unwrap(),
            vec![],
            Messages::default(),
        )
        .unwrap();
        thread::sleep(Duration::from_millis(300));
        assert_eq!(watch.finish(), Outcome::default());
    }
}
